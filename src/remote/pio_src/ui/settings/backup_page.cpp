#include "ui/settings/backup_page.h"

#include <Arduino.h>
#include <lvgl.h>

#include "backup/backup_create.h"
#include "backup/backup_job.h"
#include "backup/backup_list.h"
#include "backup/backup_restore.h"
#include "power/display_sleep.h"
#include "ui/backup_overlay.h"
#include "ui/backup_progress.h"
#include "ui/basic_controls.h"
#include "ui/omote_controls.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/settings/settings_navigation.h"
#include "ui/top_bar.h"
#include "ui/wallpaper.h"

static char lcdPendingBackupName[64] = "";
static lv_obj_t *lcdBackupConfirmBox = nullptr;

static void createBackupFromLcd(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  /*
    The same overlay a WebConfig backup gets, rather than the bar buried in the
    page. The button that starts this sits below the fold, so the progress bar
    was off-screen and the minute-plus of work looked like a freeze; 5.23
    scrolled the page to the top to cope, which the overlay makes unnecessary
    because it covers the screen whatever is scrolled where.
  */
  showBackupOverlay(false, "Started on the remote");
  setLcdBackupStatus("Creating full backup...");
  /*
    Raised for a job started here too, not just one queued from WebConfig.
    It is what keeps /api/status and the other SD endpoints off the card while
    this writes - and WebConfig can be open and polling throughout, whichever
    end started the job.
  */
  backupRequestRunning = true;
  String name;
  String error;
  if (createLcdFullBackup(name, error)) {
    setLcdBackupStatus("Backup created successfully");
  } else {
    setLcdBackupStatus(error);
  }
  backupRequestRunning = false;
  lv_refr_now(nullptr);
  vTaskDelay(pdMS_TO_TICKS(1200));
  hideBackupOverlay();
  lastWakeMs = millis();   // the sleep timer starts when the job finishes
  pendingUiRefresh = true;
}

static void confirmBackupRestore(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED || !lcdBackupConfirmBox) return;
  const char *choice = lv_msgbox_get_active_btn_text(lcdBackupConfirmBox);
  bool restore = choice && strcmp(choice, "Restore") == 0;
  lv_msgbox_close(lcdBackupConfirmBox);
  lcdBackupConfirmBox = nullptr;
  if (!restore) return;

  showBackupOverlay(true, "Started on the remote");
  setLcdBackupStatus("Restoring full backup...");
  backupRequestRunning = true;   // see createBackupFromLcd()
  String error;
  if (restoreLcdFullBackup(lcdPendingBackupName, error)) {
    setLcdBackupStatus(restoreNeedsRestart ? "Restored. The remote will restart" : "Restore complete");
  } else {
    setLcdBackupStatus(error);
  }
  backupRequestRunning = false;
  lv_refr_now(nullptr);
  vTaskDelay(pdMS_TO_TICKS(1200));
  hideBackupOverlay();
  lastWakeMs = millis();   // the sleep timer starts when the job finishes
  pendingUiRefresh = true;
}

static void chooseLcdBackup(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  int index = (int)(intptr_t)lv_event_get_user_data(e);
  if (index < 0 || index >= lcdBackupCount) return;
  strlcpy(lcdPendingBackupName, lcdBackupEntries[index].name,
          sizeof(lcdPendingBackupName));
  static const char *buttons[] = {"Restore", "Cancel", ""};
  const char *category = lcdBackupEntries[index].category;
  // A category export merges into the current configuration; only a full
  // backup replaces it. Say which, because the two are not undoable alike.
  bool isFull = strcmp(category, "full-backup") == 0;
  static char title[48];
  if (isFull) {
    strlcpy(title, "Restore full backup?", sizeof(title));
  } else {
    snprintf(title, sizeof(title), "Merge %s backup?",
             (strcmp(category, "learned-device") == 0 ||
              strcmp(category, "device") == 0) ? "device" : category);
  }
  lcdBackupConfirmBox = lv_msgbox_create(
    lv_scr_act(), title, lcdBackupEntries[index].displayDate,
    buttons, false);
  lv_obj_set_width(lcdBackupConfirmBox, 220);
  lv_obj_center(lcdBackupConfirmBox);
  lv_obj_add_event_cb(lcdBackupConfirmBox, confirmBackupRestore,
                      LV_EVENT_VALUE_CHANGED, nullptr);
}

static void renderBackupRestorePageOmote() {
  // y=44, not 4 - clears the back button's (8,6)-(50,36) footprint.
  lv_obj_t *create = makeOmoteButton(content, "Create full backup", 8, 44, 224, 38,
                                     lvRgb(0x21, 0x96, 0xF3));
  lv_obj_add_event_cb(create, createBackupFromLcd, LV_EVENT_CLICKED, nullptr);
  lv_obj_t *statusLabel = makeLabel(
    content, lcdBackupStatus[0] ? lcdBackupStatus : "Backups are saved on the SD card",
    10, 90, &lv_font_montserrat_10, textPrimary());
  lv_obj_set_style_text_opa(statusLabel, LV_OPA_60, 0);
  lcdBackupStatusLabel = statusLabel;
  lcdBackupTrack = makeLcdBackupTrack(content, 104);
  lcdBackupAnimBar = makeLcdBackupAnimBar(content, 104);

  loadLcdBackupEntries();
  makeLabel(content, "Restore a backup", 10, 116, &lv_font_montserrat_12, textPrimary());
  if (!lcdBackupCount) {
    lv_obj_t *none = makeLabel(content, "No full backups found", 10, 145,
                               &lv_font_montserrat_12, textPrimary());
    lv_obj_set_style_text_opa(none, LV_OPA_60, 0);
    return;
  }
  for (uint8_t index = 0; index < lcdBackupCount; index++) {
    lv_obj_t *backup = makeOmoteButton(content, lcdBackupEntries[index].displayDate,
                                       8, 140 + index * 42, 224, 36);
    lv_obj_add_event_cb(backup, chooseLcdBackup, LV_EVENT_CLICKED,
                        (void *)(intptr_t)index);
  }
}

void renderBackupRestorePage() {
  setCinematicBackground(false);
  configureContent(42, 278, false);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLL_MOMENTUM);
  lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLL_ELASTIC);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_ACTIVE);
  lv_obj_set_style_pad_bottom(content, 18, 0);
  renderTopBar("Backup / Restore", false);
  renderSettingsBackButton();
  // OMOTE layouts, drawn Stormy in style 2
  renderBackupRestorePageOmote();
}
