#include "backup/backup_job.h"

#include <Arduino.h>
#include <lvgl.h>

#include "backup/backup_create.h"
#include "backup/backup_restore.h"
#include "power/display_sleep.h"
#include "ui/backup_overlay.h"
#include "ui/backup_progress.h"
#include "ui/pages.h"
#include "web/runtime_config_api.h"

/*
  A backup asked for over HTTP is run by the Arduino loop, not by the request.

  Doing it inside the handler meant one blocking call of about 85 seconds. The
  web server takes a single connection at a time, so nothing could ask how far
  along it was - WebConfig showed 5% for a minute and a half and looked hung -
  and the progress helpers ignore any core but 1, so nothing was being measured
  either. It also put the writing on core 0, racing the loop for the SD card.

  Running it where the LCD menu runs it fixes all three at once: the progress
  bar is driven, there is no second user of the card, and the request returns
  immediately so /api/backups/progress can be polled while it works.
*/
volatile bool backupRequestPending = false;
volatile bool backupRequestRunning = false;
volatile bool restoreRequestPending = false;

// A restored backup brought Bluetooth pairings, which are read at a start only.
volatile bool restoreNeedsRestart = false;
char restoreRequestName[64] = "";
char backupRequestName[64] = "";

// Shown under the overlay title. Studio sets it for ORUSB RESTORE and
// serviceQueuedBackup() puts it back afterwards.
const char *backupRequestOrigin = "Started from WebConfig";
char backupRequestError[128] = "";

// Set when a queued restore finishes, so the configuration reload that follows
// it restarts the sleep timer too - see serviceQueuedBackup().
bool restoreReloadRestartsSleepTimer = false;

/*
  True while the Arduino loop is writing or reading a backup.

  Nothing locks the SD card between the loop and the HTTP worker, so any
  endpoint that touches the card while a backup is being written is a second
  user of it - and the result was short writes. createLcdFullBackup() then
  found the file smaller than measureJsonPretty() predicted and started over,
  which is the "100% back to 70%, again and again" the user saw: WebConfig's
  own polling (the backup list, the runtime config) was corrupting the write it
  was watching. Three attempts could all lose the same way.

  Refusing those reads for the minute or so a backup takes is far better than
  rewriting several megabytes two or three times.
*/
bool sdBusyWithBackupJob() {
  return backupRequestRunning || backupRequestPending || restoreRequestPending;
}

void serviceQueuedBackup() {
  if (backupRequestRunning) return;
  if (!backupRequestPending && !restoreRequestPending) return;
  bool restoring = restoreRequestPending;
  backupRequestPending = false;
  restoreRequestPending = false;
  backupRequestRunning = true;
  /*
    Announced through setLcdBackupStatus() so the bar actually appears.

    It is what un-hides the animated bar - on a message ending in "..." - and
    the LCD menu has always called it. The queued path did not, so the whole
    backup ran with the bar hidden and stepLcdBackupAnim() returning early: the
    percentages were being computed and drawn nowhere.
  */
  showBackupOverlay(restoring, backupRequestOrigin);
  setLcdBackupStatus(restoring ? "Restoring full backup..." : "Creating full backup...");
  String createdName;
  String error;
  uint32_t startedMs = millis();
  bool ok;
  if (restoring) {
    // reloadNow=false: the model is rebuilt through scheduleRuntimeReloadAfterSync().
    ok = restoreLcdFullBackup(restoreRequestName, error, false);
    createdName = restoreRequestName;
  } else {
    ok = createLcdFullBackup(createdName, error);
  }
  if (ok) {
    strlcpy(backupRequestName, createdName.c_str(), sizeof(backupRequestName));
    backupRequestError[0] = '\0';
  } else {
    backupRequestName[0] = '\0';
    strlcpy(backupRequestError, error.c_str(), sizeof(backupRequestError));
  }
  setLcdBackupStatus(ok ? (!restoring ? "Backup created successfully" :
                           restoreNeedsRestart ? "Restored. The remote will restart" : "Restore complete")
                        : error);
  Serial.printf("%s (%s): %s %s took=%ums\n",
                restoring ? "SD restore" : "Backup create", backupRequestOrigin,
                ok ? createdName.c_str() : "-", ok ? "ok" : error.c_str(),
                (unsigned)(millis() - startedMs));
  lv_refr_now(nullptr);
  vTaskDelay(pdMS_TO_TICKS(1200));   // let the finished message be read
  hideBackupOverlay();
  backupRequestOrigin = "Started from WebConfig";
  backupRequestRunning = false;
  // The sleep timer starts now, not when the job began. It counted from the
  // last touch before a minute or more of blocking work, so the first loop
  // after the overlay closed found it long expired and put the LCD straight
  // out the moment the job reached 100%.
  lastWakeMs = millis();
  if (restoring && ok) {
    scheduleRuntimeReloadAfterSync();
    restoreReloadRestartsSleepTimer = true;   // the reload is more seconds of work
  }
  pendingUiRefresh = true;
}
