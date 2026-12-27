#pragma once

#include <Arduino.h>
#include <lvgl.h>

bool lvSdReady(lv_fs_drv_t *drv);
void *lvSdOpen(lv_fs_drv_t *drv, const char *path, lv_fs_mode_t mode);
lv_fs_res_t lvSdClose(lv_fs_drv_t *drv, void *filePointer);
lv_fs_res_t lvSdRead(lv_fs_drv_t *drv, void *filePointer, void *buffer,
                     uint32_t bytesToRead, uint32_t *bytesRead);
lv_fs_res_t lvSdSeek(lv_fs_drv_t *drv, void *filePointer, uint32_t position,
                     lv_fs_whence_t whence);
lv_fs_res_t lvSdTell(lv_fs_drv_t *drv, void *filePointer, uint32_t *position);
