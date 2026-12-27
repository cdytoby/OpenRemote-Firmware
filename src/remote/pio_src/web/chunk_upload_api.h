#pragma once

#include <Arduino.h>

void handleChunkUploadCancel();
void handleChunkUploadBegin();
void handleChunkUploadStatus();
void handleChunkUploadData();
void handleChunkUploadVerify();
void handleChunkUploadFinish();
