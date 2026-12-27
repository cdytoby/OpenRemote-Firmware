#pragma once

#include <Arduino.h>

extern bool sdBrowserUploadOk;

void handleSdBrowseList();
void handleSdBrowseSize();
void handleSdBrowseDownload();
void handleSdBrowseMkdir();
void handleSdBrowseRename();
void handleSdBrowseCopy();
void handleSdBrowseDelete();
void handleSdBrowseUploadData();
