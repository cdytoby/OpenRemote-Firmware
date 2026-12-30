#include "weather/weather_service.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>

#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "network/wifi_profiles.h"
#include "settings/settings_cache.h"
#include "settings/user_settings.h"
#include "storage/psram_json_allocator.h"
#include "widgets/widget_fullscreen.h"
#include "widgets/widget_instance.h"
#include "widgets/widget_refresh.h"
#include "widgets/widget_settings.h"

WeatherReading weatherReading = { false, 0, 0.0f, 0.0f, 0.0f, false, -1, "", false };
uint32_t weatherNextAttemptMs = 0;
bool weatherWidgetPlaced = false;
bool weatherFetchWanted = false;
bool weatherOwnsRadio = false;
static uint32_t weatherRadioStartedMs = 0;
static time_t weatherLastSlotEpoch = 0;

/*
  WMO weather interpretation codes, which is what Open-Meteo reports. Grouped
  rather than listed one by one - the distinction between "slight" and
  "moderate" drizzle is not worth a line on a 224px tile.
*/
static const char *weatherConditionText(int code) {
  if (code == 0) return "Clear";
  if (code == 1) return "Mainly clear";
  if (code == 2) return "Partly cloudy";
  if (code == 3) return "Overcast";
  if (code == 45 || code == 48) return "Fog";
  if (code >= 51 && code <= 57) return "Drizzle";
  if (code >= 61 && code <= 67) return "Rain";
  if (code >= 71 && code <= 77) return "Snow";
  if (code >= 80 && code <= 82) return "Showers";
  if (code == 85 || code == 86) return "Snow showers";
  if (code == 95) return "Thunderstorm";
  if (code == 96 || code == 99) return "Thunderstorm, hail";
  return "Unknown";
}

/*
  The forecast survives deep sleep and reboots.

  The refresh schedule was already correct - fetch only when the clock crosses
  into a new slot - but both the reading and the slot it belonged to lived
  only in RAM. Deep sleep therefore reset weatherLastSlotEpoch to zero, every
  slot looked new on waking, and the remote brought Wi-Fi up for a forecast it
  had already had. On a remote that sleeps often that is most of its Wi-Fi
  usage, spent re-fetching a number that does not change more than once an
  hour at best, and up to once a day at the longest interval.

  Stored in NVS rather than RTC memory on purpose: RTC memory would cover deep
  sleep but not a power cycle or a crash reboot, and those lose the forecast
  just as effectively. A fetch writes at most once per slot, so twenty-four
  writes a day at the shortest interval and one at the longest - nothing
  against the flash's endurance.
*/
static void saveWeatherReading() {
  preferences.begin(PREFERENCES_NAMESPACE, false);
  preferences.putBool("wxValid", weatherReading.valid);
  preferences.putFloat("wxTemp", weatherReading.temperatureC);
  preferences.putFloat("wxHigh", weatherReading.highC);
  preferences.putFloat("wxLow", weatherReading.lowC);
  preferences.putBool("wxRange", weatherReading.rangeValid);
  preferences.putShort("wxCode", weatherReading.code);
  preferences.putString("wxCond", weatherReading.condition);
  preferences.putULong64("wxSlot", (uint64_t)weatherLastSlotEpoch);
  // Stored beside the reading so a change of location or interval invalidates
  // it: a cached Canberra forecast must not be shown for a remote that has
  // since been pointed somewhere else.
  preferences.putFloat("wxLat", widgetSettings.weatherLatitude);
  preferences.putFloat("wxLon", widgetSettings.weatherLongitude);
  preferences.end();
}

void loadWeatherReading() {
  preferences.begin(PREFERENCES_NAMESPACE, true);
  bool valid = preferences.getBool("wxValid", false);
  float lat = preferences.getFloat("wxLat", 0.0f);
  float lon = preferences.getFloat("wxLon", 0.0f);
  if (valid) {
    weatherReading.temperatureC = preferences.getFloat("wxTemp", 0.0f);
    weatherReading.highC = preferences.getFloat("wxHigh", 0.0f);
    weatherReading.lowC = preferences.getFloat("wxLow", 0.0f);
    weatherReading.rangeValid = preferences.getBool("wxRange", false);
    weatherReading.code = preferences.getShort("wxCode", -1);
    String condition = preferences.getString("wxCond", "");
    strlcpy(weatherReading.condition, condition.c_str(),
            sizeof(weatherReading.condition));
    weatherLastSlotEpoch = (time_t)preferences.getULong64("wxSlot", 0);
  }
  preferences.end();
  if (!valid) return;
  // A tenth of a degree of latitude is roughly 11km - close enough that the
  // forecast is the same, far enough that a genuine move is caught.
  bool sameLocation = fabsf(lat - widgetSettings.weatherLatitude) < 0.1f &&
                      fabsf(lon - widgetSettings.weatherLongitude) < 0.1f;
  if (!sameLocation) {
    weatherLastSlotEpoch = 0;   // Force a fetch for the new location.
    Serial.println("Weather: stored forecast was for a different location, ignoring it");
    return;
  }
  weatherReading.valid = true;
  weatherReading.fetchedThisSession = false;
  Serial.printf("Weather: restored %s %.1fC (%.1f/%.1f) from storage, no fetch needed "
                "until the next slot\n",
                weatherReading.condition, weatherReading.temperatureC,
                weatherReading.highC, weatherReading.lowC);
}

/*
  The epoch at which the current refresh slot began.

  Slots are anchored at 2am local and repeat every intervalHours; because
  every selectable interval divides 24, the boundaries fall on the same clock
  times every day. Returning the slot's start as an absolute epoch (rather
  than an hour-of-day) means day, month and year rollover need no special
  handling: a slot we have already fetched simply has the same start time.
*/
static time_t weatherSlotStart(time_t epoch, uint8_t intervalHours) {
  if (intervalHours < 1) intervalHours = 1;
  tm local = {};
  localtime_r(&epoch, &local);
  int hoursSinceAnchor = (local.tm_hour - 2 + 24) % 24;
  int intoSlot = hoursSinceAnchor % (int)intervalHours;
  return epoch - (time_t)intoSlot * 3600 -
         (time_t)local.tm_min * 60 - (time_t)local.tm_sec;
}

/*
  Brings Wi-Fi up for a forecast, exactly as requestInternetTimeSync() does
  for the clock - including granting wifiOn, because startNetworkStack()
  refuses to do anything while it is false and the user's own Wi-Fi toggle
  being off must not silently disable a scheduled fetch.
*/
static void requestWeatherRadio() {
  if (!hasAnyWifiProfile()) return;
  wifiOn = true;
  ensureSelectedWifiProfile();
  weatherOwnsRadio = true;
  weatherRadioStartedMs = millis();
  networkShutdownAtMs = 0;
  if (!setupApActive || WiFi.status() != WL_CONNECTED) startNetworkStack();
  Serial.println("Weather: radio requested for a forecast");
}

static void releaseWeatherRadio() {
  if (!weatherOwnsRadio) return;
  weatherOwnsRadio = false;
  scheduleNetworkShutdown();
}

// 5 minutes after the first failure, then twice as long each time, up to an
// hour. Every attempt keeps the radio on for up to 45 seconds.
static uint8_t weatherFailures = 0;

static void retryWeatherLater(uint32_t now) {
  uint32_t minutes = min(5U << weatherFailures, 60U);
  if (weatherFailures < 4) weatherFailures++;
  weatherNextAttemptMs = now + minutes * 60UL * 1000UL;
}

/*
  Open-Meteo needs no API key and takes plain coordinates, which is why
  WebConfig resolves the town name to a latitude and longitude at setup time
  and stores those - geocoding from the remote would mean a second request
  and a second thing to fail with the radio only briefly up.

  4.11 only ever fetched when Wi-Fi happened to already be connected. On a
  battery remote it never is - the radio is off by design - so the tile sat
  on "Waiting for Wi-Fi" forever. The fetch now brings the radio up itself
  and drops it again afterwards, and runs whether or not the screen is awake
  so a 2am slot is not missed simply because nobody is holding the remote.
*/
void serviceWeatherWidget(uint32_t now) {
  static const uint32_t WEATHER_RADIO_TIMEOUT_MS = 45000UL;

  if (!weatherWidgetPlaced || !widgetSettings.weatherValidLocation) {
    releaseWeatherRadio();
    return;
  }

  time_t epoch = time(nullptr);
  bool clockUsable = epoch > 1700000000;
  time_t slot = clockUsable
    ? weatherSlotStart(epoch, widgetSettings.weatherIntervalHours) : 0;
  /*
    Later than the stored slot, not merely different from it.

    At boot seedSystemClock() installs the last known time, which is usually
    behind the real one, so the slot computed here is often earlier than the
    slot the stored forecast belongs to. Testing for inequality treated that
    as "a new slot has begun" and fetched immediately - which is why a
    restored forecast was still followed by a trip to the network on every
    boot. A slot that is earlier than the one already covered cannot be due;
    only a later one can.

    It also means a clock correction that moves time backwards costs at worst
    a delayed refresh rather than a spurious one.
  */
  if (clockUsable && slot > weatherLastSlotEpoch) {
    /*
      The boot fetch runs against a seeded clock - seedSystemClock() installs
      the last manual time during startup so nothing has to handle an epoch
      of zero - so it records a slot derived from a time that is usually
      wrong. NTP then corrects the clock, the slot changes, and without this
      the identical forecast is fetched a second time on every boot.

      Judged on millis() rather than on the wall clock, because millis() is
      monotonic and is the one thing a clock correction cannot disturb. Ten
      minutes is long enough to absorb an NTP fix arriving seconds after a
      fetch and far shorter than the one hour minimum refresh interval, so it
      can never swallow a scheduled slot.
    */
    static const uint32_t SLOT_ADOPT_GRACE_MS = 10UL * 60UL * 1000UL;
    bool readingJustTaken = weatherReading.valid && weatherReading.fetchedThisSession &&
      (now - weatherReading.fetchedAtMs) < SLOT_ADOPT_GRACE_MS;
    if (readingJustTaken) weatherLastSlotEpoch = slot;
    else weatherFetchWanted = true;
  }

  if (!weatherFetchWanted) {
    releaseWeatherRadio();
    return;
  }
  if (weatherNextAttemptMs && (int32_t)(now - weatherNextAttemptMs) < 0) {
    releaseWeatherRadio();
    return;
  }

  if (WiFi.status() != WL_CONNECTED) {
    if (!weatherOwnsRadio) {
      requestWeatherRadio();
      // hasAnyWifiProfile() may have refused. Back off rather than spin.
      if (!weatherOwnsRadio) retryWeatherLater(now);
      return;
    }
    if ((uint32_t)(now - weatherRadioStartedMs) > WEATHER_RADIO_TIMEOUT_MS) {
      Serial.println("Weather: gave up waiting for Wi-Fi to associate");
      retryWeatherLater(now);
      releaseWeatherRadio();
    }
    return;
  }

  char url[220];
  snprintf(url, sizeof(url),
           "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=temperature_2m,weather_code"
           "&daily=temperature_2m_max,temperature_2m_min"
           "&timezone=auto&forecast_days=1",
           widgetSettings.weatherLatitude, widgetSettings.weatherLongitude);

  NetworkClientSecure secure;
  // Open-Meteo is a public read-only endpoint and the remote carries no root
  // store; a failed handshake here would only ever mean no temperature.
  secure.setInsecure();

  HTTPClient http;
  http.setConnectTimeout(4000);
  http.setTimeout(8000);
  if (!http.begin(secure, url)) {
    retryWeatherLater(now);
    releaseWeatherRadio();
    Serial.println("Weather: could not open the forecast connection");
    return;
  }
  http.addHeader("Accept", "application/json");
  int status = http.GET();
  if (status < 200 || status >= 300) {
    http.end();
    retryWeatherLater(now);
    releaseWeatherRadio();
    Serial.printf("Weather: forecast request failed (HTTP %d)\n", status);
    return;
  }

  /*
    getString(), not getStream().

    Open-Meteo answers with Transfer-Encoding: chunked and no Content-Length,
    and HTTPClient::getStream() returns the raw socket with the chunk framing
    still in it. ArduinoJson then read "231\r\n{...", parsed the chunk length
    231 as a complete JSON number and returned Ok, so every check downstream
    saw a valid-but-empty document and reported a missing temperature.
    getString() removes the framing.

    This is the reverse of what 4.10 did to Homebridge discovery, on purpose:
    that reply runs to hundreds of kilobytes against roughly 135KB of free
    heap and has to be streamed. A forecast is about 560 bytes. Size decides
    which call is right, not a preference for one over the other.
  */
  String body = http.getString();
  http.end();

  JsonDocument filter(&psramJsonAllocator);
  JsonObject current = filter["current"].to<JsonObject>();
  current["temperature_2m"] = true;
  current["weather_code"] = true;
  JsonObject daily = filter["daily"].to<JsonObject>();
  daily["temperature_2m_max"] = true;
  daily["temperature_2m_min"] = true;

  JsonDocument doc(&psramJsonAllocator);
  DeserializationError parse = deserializeJson(doc, body,
                                               DeserializationOption::Filter(filter));
  if (parse) {
    retryWeatherLater(now);
    releaseWeatherRadio();
    Serial.printf("Weather: unreadable forecast (%s), %u bytes\n",
                  parse.c_str(), (unsigned)body.length());
    return;
  }

  JsonObjectConst readings = doc["current"].as<JsonObjectConst>();
  if (readings.isNull() || !readings["temperature_2m"].is<float>()) {
    retryWeatherLater(now);
    releaseWeatherRadio();
    // The length distinguishes a truncated or empty reply from a well-formed
    // one that simply does not carry the field.
    Serial.printf("Weather: no current temperature in a %u byte reply\n",
                  (unsigned)body.length());
    return;
  }

  weatherReading.temperatureC = readings["temperature_2m"] | 0.0f;
  weatherReading.code = (int16_t)(readings["weather_code"] | -1);
  strlcpy(weatherReading.condition,
          weatherConditionText(readings["weather_code"] | -1),
          sizeof(weatherReading.condition));

  JsonArrayConst highs = doc["daily"]["temperature_2m_max"].as<JsonArrayConst>();
  JsonArrayConst lows = doc["daily"]["temperature_2m_min"].as<JsonArrayConst>();
  weatherReading.rangeValid = highs.size() > 0 && lows.size() > 0;
  if (weatherReading.rangeValid) {
    weatherReading.highC = highs[0] | 0.0f;
    weatherReading.lowC = lows[0] | 0.0f;
  }

  weatherReading.valid = true;
  weatherReading.fetchedAtMs = now;
  weatherReading.fetchedThisSession = true;
  weatherFailures = 0;
  weatherNextAttemptMs = 0;
  weatherFetchWanted = false;
  /*
    Only record the slot when the clock is actually set. Marking a slot done
    against an unset clock would suppress the first real scheduled fetch
    after NTP finally lands.
  */
  if (clockUsable) weatherLastSlotEpoch = slot;
  saveWeatherReading();
  releaseWeatherRadio();
  Serial.printf("Weather: %s %.1fC (%.1f/%.1f) for %s, next slot in %u hour(s)\n",
                weatherReading.condition, weatherReading.temperatureC,
                weatherReading.highC, weatherReading.lowC,
                widgetSettings.weatherLocation,
                widgetSettings.weatherIntervalHours);

  for (uint8_t i = 0; i < widgetInstanceCount; i++) refreshWidgetInstance(widgetInstances[i]);
  refreshExpandedWidgetInstances();
}
