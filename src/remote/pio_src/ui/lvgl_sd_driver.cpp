#include "ui/lvgl_sd_driver.h"

#include <Arduino.h>
#include <lvgl.h>
#include <SD.h>

#include "storage/sd_card.h"

bool lvSdReady(lv_fs_drv_t *drv) {
  (void)drv;
  return sdReady;
}

void *lvSdOpen(lv_fs_drv_t *drv, const char *path, lv_fs_mode_t mode) {
  (void)drv;
  if (!sdReady || !(mode & LV_FS_MODE_RD)) return nullptr;
  File opened = SD.open(path, FILE_READ);
  if (!opened) return nullptr;
  return new File(opened);
}

lv_fs_res_t lvSdClose(lv_fs_drv_t *drv, void *filePointer) {
  (void)drv;
  File *file = static_cast<File *>(filePointer);
  if (!file) return LV_FS_RES_INV_PARAM;
  file->close();
  delete file;
  return LV_FS_RES_OK;
}

lv_fs_res_t lvSdRead(lv_fs_drv_t *drv, void *filePointer, void *buffer,
                     uint32_t bytesToRead, uint32_t *bytesRead) {
  (void)drv;
  File *file = static_cast<File *>(filePointer);
  if (!file) return LV_FS_RES_INV_PARAM;
  *bytesRead = file->read(static_cast<uint8_t *>(buffer), bytesToRead);
  return LV_FS_RES_OK;
}

lv_fs_res_t lvSdSeek(lv_fs_drv_t *drv, void *filePointer, uint32_t position,
                     lv_fs_whence_t whence) {
  (void)drv;
  File *file = static_cast<File *>(filePointer);
  if (!file) return LV_FS_RES_INV_PARAM;
  uint32_t target = position;
  if (whence == LV_FS_SEEK_CUR) target = file->position() + position;
  else if (whence == LV_FS_SEEK_END) target = file->size() + position;
  return file->seek(target) ? LV_FS_RES_OK : LV_FS_RES_FS_ERR;
}

lv_fs_res_t lvSdTell(lv_fs_drv_t *drv, void *filePointer, uint32_t *position) {
  (void)drv;
  File *file = static_cast<File *>(filePointer);
  if (!file) return LV_FS_RES_INV_PARAM;
  *position = file->position();
  return LV_FS_RES_OK;
}
