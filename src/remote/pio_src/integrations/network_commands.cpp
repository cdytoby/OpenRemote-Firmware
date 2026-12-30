#include "integrations/network_commands.h"

#include <Arduino.h>
#include <WiFi.h>
#include <atomic>
#include <mutex>
#include <new>

#include "control/power_memory.h"
#include "integrations/home_assistant.h"
#include "integrations/homebridge.h"
#include "integrations/live_state.h"
#include "integrations/mqtt.h"
#include "model/device_lookup.h"
#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "network/wifi_profiles.h"
#include "network/wifi_scan.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"
#include "ui/command_feedback.h"

struct NetworkJob {
  enum Kind : uint8_t {
    HOME_ASSISTANT, HOMEBRIDGE, MQTT_PUBLISH, MQTT_CONNECT,   // from the user
    HOME_ASSISTANT_STATE, MQTT_WATCH, MQTT_CLOSE,             // for the tiles
    END_TASK
  } kind = END_TASK;
  uint32_t ticket = 0;
  unsigned long startedMs = 0;
  uint32_t limitMs = 0;
  bool mayStartWifi = false;   // even if Wi-Fi is switched off in Settings
  bool radioRequested = false;
  String label;

  HomeAssistantCall homeAssistant;
  String refreshEntity;        // to read again after the command
  HomebridgeLogin homebridge;
  DeviceCommand homebridgeCommand = {};   // uses no pointers
  MqttLogin mqtt;
  String mqttTopic;
  String mqttPayload;
  bool mqttRetain = false;

  char powerDeviceId[48] = {};
  bool powerOn = false;

  bool ok = false;
  uint32_t tookMs = 0;
  String error;
};

static const uint32_t NETWORK_TASK_STACK = 8192;
static const uint32_t NETWORK_TASK_IDLE_MS = 5000UL;
static const uint32_t STATUS_LIMIT_MS = 12000UL;
static const uint32_t STATUS_RETRY_MS = 30000UL;
static const uint32_t HOME_ASSISTANT_POLL_MS = 2500UL;
static const uint32_t MQTT_SESSION_MS = 20000UL;
// Wi-Fi stays connected this long, so that the next command is sent at once.
static const uint32_t NETWORK_LINGER_MS = 15000UL;

// The user's command. Any task may claim a free one; then only the loop has it.
enum CommandState : uint8_t { COMMAND_FREE, COMMAND_CLAIMED, COMMAND_QUEUED };
static std::atomic<CommandState> commandState{COMMAND_FREE};
static std::atomic<uint32_t> commandTicket{0};
static NetworkJob *commandJob = nullptr;

// Reading states for the tiles. Only the loop uses it.
static NetworkJob *statusJob = nullptr;
static bool statusJobReady = false;

// What the task is working on. It may touch the job until it sets taskJobDone.
static TaskHandle_t taskHandle = nullptr;
static std::atomic<NetworkJob *> taskJob{nullptr};
static std::atomic<bool> taskJobDone{false};
static std::atomic<bool> mqttConnected{false};
static unsigned long taskIdleSinceMs = 0;

static std::mutex resultLock;
static uint32_t resultTicket = 0;
static bool resultOk = false;
static String resultError;

static bool watchingHomeAssistant = false;
static bool watchingMqtt = false;
static unsigned long nextHomeAssistantPollMs = 0;
static unsigned long nextMqttConnectMs = 0;
static unsigned long mqttLastPublishMs = 0;
static uint8_t homeAssistantPollCursor = 0;
static uint8_t homeAssistantFirstReads = 0;   // tiles that just appeared
static bool homeAssistantUnreachable = false;
static String refreshEntity;
static std::atomic<bool> mqttRestartWanted{false};

// In PSRAM; internal RAM is short.
bool allocateNetworkCommands() {
  void *memory = ps_calloc(2, sizeof(NetworkJob));
  if (!memory) return false;
  commandJob = new (memory) NetworkJob();
  statusJob = new (static_cast<NetworkJob *>(memory) + 1) NetworkJob();
  return true;
}

bool isNetworkCommand(const DeviceCommand &command) {
  return command.kind == DeviceCommand::HOMEASSISTANT ||
         command.kind == DeviceCommand::HOMEBRIDGE || command.kind == DeviceCommand::MQTT;
}

bool networkCommandPending(uint32_t ticket) {
  return ticket && commandTicket == ticket;
}

bool networkTaskBusy() {
  return commandState != COMMAND_FREE || taskJob.load();
}

bool networkCommandsNeedRadio() {
  return networkTaskBusy() || statusJobReady || watchingHomeAssistant || mqttConnected;
}

bool mqttSessionConnected() {
  return mqttConnected;
}

void restartMqttSession() {
  mqttRestartWanted = true;
}

// ---- Starting a command, from any task.

static bool claimCommand() {
  CommandState expected = COMMAND_FREE;
  return commandState.compare_exchange_strong(expected, COMMAND_CLAIMED);
}

static void queueCommand(uint32_t *ticket) {
  static std::atomic<uint32_t> lastTicket{0};
  uint32_t mine = ++lastTicket;
  if (!mine) mine = ++lastTicket;
  commandJob->ticket = mine;
  commandJob->startedMs = millis();
  commandJob->limitMs = networkTimeoutSeconds * 1000UL;
  if (ticket) *ticket = mine;
  commandTicket = mine;
  commandState = COMMAND_QUEUED;
}

static bool prepareCommand(const DeviceCommand &command, NetworkJob &job) {
  job.label = command.label;
  if (command.kind == DeviceCommand::HOMEASSISTANT) {
    job.kind = NetworkJob::HOME_ASSISTANT;
    if (command.haShowState) job.refreshEntity = command.haEntityId;
    return prepareHomeAssistantCall(command, job.homeAssistant);
  }
  if (command.kind == DeviceCommand::HOMEBRIDGE) {
    job.kind = NetworkJob::HOMEBRIDGE;
    job.homebridge = savedHomebridgeLogin();
    job.homebridgeCommand = command;
    return command.homebridgeAccessoryId[0] && command.homebridgeCharacteristic[0];
  }
  job.kind = NetworkJob::MQTT_PUBLISH;
  job.mayStartWifi = true;
  if (!mqttConfigured()) {
    Serial.println("MQTT: no broker configured");
    return false;
  }
  // A tile with only a state topic is an indicator; there is nothing to send.
  if (!command.mqttTopic || !command.mqttTopic[0]) return false;
  job.mqttTopic = command.mqttTopic;
  job.mqttPayload = command.mqttPayload ? command.mqttPayload : "";
  job.mqttRetain = command.mqttRetain;
  return true;
}

RuntimeCommandResult startNetworkCommand(const DeviceCommand &command, uint32_t *ticket,
                                         const char *powerDeviceId, bool powerOn) {
  if (!claimCommand()) return RUNTIME_COMMAND_BUSY;
  *commandJob = NetworkJob();
  if (!prepareCommand(command, *commandJob)) {
    commandState = COMMAND_FREE;
    return RUNTIME_COMMAND_FAILED;
  }
  strlcpy(commandJob->powerDeviceId, powerDeviceId ? powerDeviceId : "",
          sizeof(commandJob->powerDeviceId));
  commandJob->powerOn = powerOn;
  queueCommand(ticket);
  return RUNTIME_COMMAND_SENT;
}

RuntimeCommandResult startMqttConnectTest(uint32_t *ticket) {
  if (!claimCommand()) return RUNTIME_COMMAND_BUSY;
  *commandJob = NetworkJob();
  commandJob->kind = NetworkJob::MQTT_CONNECT;
  commandJob->label = "connection test";
  commandJob->mayStartWifi = true;
  if (!mqttConfigured()) {
    commandState = COMMAND_FREE;
    return RUNTIME_COMMAND_FAILED;
  }
  queueCommand(ticket);
  return RUNTIME_COMMAND_SENT;
}

bool waitForNetworkCommand(uint32_t ticket, String &error) {
  // Longer than any command takes, in case the loop itself is held up.
  unsigned long started = millis();
  while (networkCommandPending(ticket) && millis() - started < 60000UL) delay(10);
  std::lock_guard<std::mutex> lock(resultLock);
  if (resultTicket != ticket) {
    error = "The remote did not finish the command";
    return false;
  }
  error = resultError;
  return resultOk;
}

// ---- The task.

static void runJob(NetworkJob &job) {
  unsigned long started = millis();
  // Whatever Wi-Fi took is gone, but leave enough for one real attempt.
  uint32_t used = started - job.startedMs;
  uint32_t limitMs = used + 2000UL < job.limitMs ? job.limitMs - used : 2000UL;
  switch (job.kind) {
    case NetworkJob::HOME_ASSISTANT:
      job.ok = sendHomeAssistantCall(job.homeAssistant, limitMs, job.error);
      break;
    case NetworkJob::HOME_ASSISTANT_STATE:
      job.ok = readHomeAssistantState(job.homeAssistant, job.refreshEntity, job.error);
      break;
    case NetworkJob::HOMEBRIDGE:
      job.ok = sendHomebridgeCommand(job.homebridge, job.homebridgeCommand, limitMs, job.error);
      break;
    case NetworkJob::MQTT_PUBLISH:
      job.ok = connectMqtt(job.mqtt, limitMs, job.error) &&
               publishMqtt(job.mqttTopic, job.mqttPayload, job.mqttRetain, job.error);
      break;
    case NetworkJob::MQTT_CONNECT:
      job.ok = connectMqtt(job.mqtt, limitMs, job.error);
      break;
    case NetworkJob::MQTT_WATCH:   // short, because commands wait for it
      job.ok = connectMqtt(job.mqtt, 4000, job.error);
      break;
    case NetworkJob::MQTT_CLOSE:
      disconnectMqtt();
      job.ok = true;
      break;
    case NetworkJob::END_TASK:
      job.ok = true;
      break;
  }
  job.tookMs = millis() - started;
}

static void networkTask(void *) {
  while (true) {
    ulTaskNotifyTake(pdTRUE, mqttConnected ? pdMS_TO_TICKS(50) : portMAX_DELAY);
    NetworkJob *job = taskJob;
    if (job && !taskJobDone) {
      runJob(*job);
      mqttConnected = serviceMqttSession();
      bool ending = job->kind == NetworkJob::END_TASK;
      if (ending) {
        Serial.printf("Network task: ended (%u bytes of its stack never used, internal heap %u)\n",
                      (unsigned)uxTaskGetStackHighWaterMark(nullptr),
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
      }
      taskJobDone = true;   // the loop may reuse the job from here on
      if (ending) vTaskDelete(nullptr);
    } else {
      mqttConnected = serviceMqttSession();
    }
  }
}

static bool giveToTask(NetworkJob &job) {
  // Its stack is internal RAM that Bluetooth needs too, so it exists only
  // while there is something to do.
  if (!taskHandle &&
      xTaskCreatePinnedToCore(networkTask, "or_network", NETWORK_TASK_STACK, nullptr, 1,
                              &taskHandle, 0) != pdPASS) {
    taskHandle = nullptr;
    return false;
  }
  taskJobDone = false;
  taskJob = &job;
  xTaskNotifyGive(taskHandle);
  return true;
}

// ---- The loop.

static void finishCommand(unsigned long now) {
  NetworkJob &job = *commandJob;
  if (job.ok) {
    Serial.printf("Network command: %s sent in %lu ms\n", job.label.c_str(),
                  now - job.startedMs);
    if (job.powerDeviceId[0]) {
      Device *device = findRuntimeDevice(job.powerDeviceId);
      if (device) rememberDevicePower(*device, job.powerOn);
    }
    if (job.refreshEntity.length()) refreshEntity = job.refreshEntity;
    flashCommandFeedback();
  } else {
    Serial.printf("Network command: %s not sent after %lu ms - %s\n", job.label.c_str(),
                  now - job.startedMs, job.error.c_str());
  }
  if (job.kind == NetworkJob::MQTT_PUBLISH || job.kind == NetworkJob::MQTT_CONNECT) {
    mqttLastPublishMs = now;
  }
  {
    std::lock_guard<std::mutex> lock(resultLock);
    resultTicket = job.ticket;
    resultOk = job.ok;
    resultError = job.error;
  }
  commandTicket = 0;
  commandState = COMMAND_FREE;
}

static void finishStatus(unsigned long now) {
  NetworkJob &job = *statusJob;
  if (!job.ok) Serial.printf("Live tiles: %s\n", job.error.c_str());
  if (job.kind == NetworkJob::HOME_ASSISTANT_STATE) {
    // Not again at once if it could not be reached; commands wait for this.
    homeAssistantUnreachable = !job.ok &&
      (WiFi.status() != WL_CONNECTED || now - job.startedMs >= 1000UL);
    if (homeAssistantUnreachable) {
      nextHomeAssistantPollMs = now + STATUS_RETRY_MS;
    } else if (homeAssistantFirstReads) {
      homeAssistantFirstReads--;
      nextHomeAssistantPollMs = now;
    } else {
      nextHomeAssistantPollMs = now + HOME_ASSISTANT_POLL_MS;
    }
  } else if (job.kind == NetworkJob::MQTT_WATCH && !job.ok) {
    nextMqttConnectMs = now + STATUS_RETRY_MS;
  }
  statusJobReady = false;
}

static void letWifiLinger(bool reached) {
  scheduleNetworkShutdown(reached && !displaySleeping ? NETWORK_LINGER_MS
                                                      : NETWORK_IDLE_SHUTDOWN_MS);
}

static void finishJob(NetworkJob &job, unsigned long now) {
  bool reached = job.ok;
  if (&job == commandJob) finishCommand(now);
  else finishStatus(now);
  letWifiLinger(reached);
}

static void prepareStatusJob(NetworkJob::Kind kind, unsigned long now) {
  *statusJob = NetworkJob();
  statusJob->kind = kind;
  statusJob->startedMs = now;
  statusJob->limitMs = STATUS_LIMIT_MS;
  statusJob->mayStartWifi = true;
  statusJobReady = true;
}

// Tiles that came into view are read one after the other, without the pause.
static void noteShownEntities(const char *const entities[], uint8_t count, unsigned long now) {
  static const char *shownFirst = nullptr;
  static uint8_t shownCount = 0;
  const char *first = count ? entities[0] : nullptr;
  if (first == shownFirst && count == shownCount) return;
  shownFirst = first;
  shownCount = count;
  homeAssistantPollCursor = 0;
  homeAssistantFirstReads = count;
  if (count && !homeAssistantUnreachable) nextHomeAssistantPollMs = now;
}

// Only the page on the screen, and only while the screen is on.
static void chooseStatusJob(unsigned long now) {
  static unsigned long nextLookMs = 0;
  static const char *entities[MAX_LIVE_STATES];
  static const char *topics[MAX_LIVE_STATES];
  if (statusJobReady && displaySleeping && statusJob->kind != NetworkJob::MQTT_CLOSE) {
    statusJobReady = false;   // still waiting for Wi-Fi
    scheduleNetworkShutdown();
  }
  if (statusJobReady || (int32_t)(now - nextLookMs) < 0) return;
  nextLookMs = now + 100UL;

  uint8_t entityCount = !displaySleeping && homeAssistantConfigured()
    ? collectHomeAssistantEntities(entities, MAX_LIVE_STATES) : 0;
  watchingMqtt = !displaySleeping && mqttConfigured() &&
    collectMqttStateTopics(topics, MAX_LIVE_STATES);
  noteShownEntities(entities, entityCount, now);
  bool wasWatching = watchingHomeAssistant;
  watchingHomeAssistant = entityCount > 0;
  if (wasWatching && !watchingHomeAssistant) letWifiLinger(true);

  if (mqttRestartWanted.exchange(false)) {
    nextMqttConnectMs = now;
    if (mqttConnected) {
      prepareStatusJob(NetworkJob::MQTT_CLOSE, now);
      return;
    }
  }
  if (mqttConnected && !watchingMqtt && now - mqttLastPublishMs >= MQTT_SESSION_MS) {
    prepareStatusJob(NetworkJob::MQTT_CLOSE, now);
    return;
  }
  if (watchingMqtt && !mqttConnected && (int32_t)(now - nextMqttConnectMs) >= 0) {
    prepareStatusJob(NetworkJob::MQTT_WATCH, now);
    return;
  }
  if (!watchingHomeAssistant) {
    refreshEntity = "";
    return;
  }
  // A tile that was just pressed jumps the queue.
  String entity = refreshEntity;
  refreshEntity = "";
  if (!entity.length()) {
    if ((int32_t)(now - nextHomeAssistantPollMs) < 0) return;
    if (homeAssistantPollCursor >= entityCount) homeAssistantPollCursor = 0;
    entity = entities[homeAssistantPollCursor++];
  }
  prepareStatusJob(NetworkJob::HOME_ASSISTANT_STATE, now);
  statusJob->refreshEntity = entity;
  statusJob->homeAssistant = homeAssistantStateCall(entity);
}

enum RadioState : uint8_t { RADIO_READY, RADIO_WAIT, RADIO_FAILED };
static RadioState radioFor(NetworkJob &job, unsigned long now) {
  if (job.kind == NetworkJob::MQTT_CLOSE || WiFi.status() == WL_CONNECTED) return RADIO_READY;
  if (now - job.startedMs >= job.limitMs) {
    job.error = "Could not connect OpenRemote to its saved Wi-Fi network";
    return RADIO_FAILED;
  }
  if (job.radioRequested || wifiScanPending) return RADIO_WAIT;
  if (setupApActive || !hasAnyWifiProfile() || (!wifiOn && !job.mayStartWifi)) {
    job.error = setupApActive ? "The setup network is open"
              : !wifiOn ? "Wi-Fi is off" : "No saved Wi-Fi network";
    return RADIO_FAILED;
  }
  wifiOn = true;
  ensureSelectedWifiProfile();
  networkShutdownAtMs = 0;
  job.radioRequested = true;
  if (!networkStackActive) startNetworkStack();
  return RADIO_WAIT;
}

void serviceNetworkCommands(unsigned long now) {
  if (NetworkJob *job = taskJob) {
    if (!taskJobDone) return;
    taskJob = nullptr;
    taskIdleSinceMs = now;
    if (job->kind == NetworkJob::END_TASK) {
      taskHandle = nullptr;
      return;
    }
    finishJob(*job, now);
  }

  static bool wasConnected = false;
  if (wasConnected && !mqttConnected) scheduleNetworkShutdown();
  wasConnected = mqttConnected;

  chooseStatusJob(now);
  NetworkJob *next = commandState == COMMAND_QUEUED ? commandJob
                   : statusJobReady ? statusJob : nullptr;
  if (!next) {
    if (taskHandle && !mqttConnected && !watchingHomeAssistant &&
        now - taskIdleSinceMs >= NETWORK_TASK_IDLE_MS) {
      *statusJob = NetworkJob();   // its kind is END_TASK
      giveToTask(*statusJob);
    }
    return;
  }

  RadioState radio = radioFor(*next, now);
  if (radio == RADIO_WAIT) return;
  if (radio == RADIO_READY) {
    if (next->kind == NetworkJob::MQTT_PUBLISH || next->kind == NetworkJob::MQTT_CONNECT ||
        next->kind == NetworkJob::MQTT_WATCH) next->mqtt = savedMqttLogin();
    if (giveToTask(*next)) return;
    next->error = "Not enough memory";
  }
  finishJob(*next, millis());
}
