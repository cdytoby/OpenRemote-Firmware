#pragma once

#include <Arduino.h>

static const char *const IRDB_PATH = "/irdb/OpenRemote.irdb";
static const char *const IRDB_SEARCH_INDEX_PATH = "/irdb/search.jsonl";
static const char *const IRDB_DETAIL_DIR = "/irdb/details";

/*
  Where the outgoing database goes when a new one is installed.

  It used to land in two different places depending on which upload route was
  used - /irdb/OpenRemote.previous.irdb from the chunked path, and
  /backups/OpenRemote.previous.irdb from the older multipart one. The second is
  plainly wrong: it drops 114MB into the folder the user's actual backups live
  in, where it looks like a backup, and it is why an SD card holding "small
  backups" had grown by 142MB with nothing to show for it.

  One place now, named for what it is. Under /irdb, which isBackupExcludedPath()
  already refuses, so a rollback copy can never be swept into a backup.
*/
static const char *const IRDB_ROLLBACK_DIR = "/irdb/Rollback";
static const char *const IRDB_ROLLBACK_PATH = "/irdb/Rollback/OpenRemote.irdb";
static const char *const IRDB_MANIFEST_PATH = "/irdb/manifest.json";
static const char *const IRDB_ALT_MANIFEST_PATH = "/irdb/Database Manifest.json";

struct IrdbEmbeddedIndex {
  bool present = false;
  uint64_t searchOffset = 0;
  uint64_t searchLength = 0;
  uint64_t detailOffset = 0;
  uint64_t detailLength = 0;
  uint32_t deviceCount = 0;
  uint32_t formatVersion = 0;
  // Version 2 adds a small JSON blob describing the database itself - device
  // count and build date - in the twelve footer bytes version 1 reserved.
  uint64_t metaOffset = 0;
  uint32_t metaLength = 0;
};

extern char irdbBuildDate[28];
extern uint32_t irdbDeviceCount;

void loadIrdbMetadata();
bool rollbackExistingIrdb();
bool readIrdbEmbeddedIndex(IrdbEmbeddedIndex &out);
bool irdbSearchAvailable();
bool irdbDetailAvailable();
