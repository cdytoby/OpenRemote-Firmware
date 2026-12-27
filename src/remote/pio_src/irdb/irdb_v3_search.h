#pragma once

#include <Arduino.h>

#include "irdb/irdb_metadata.h"

static const size_t IRDB_V3_MAX_LINE = 1024;

void handleIrdbSearchV3(const IrdbEmbeddedIndex &embedded, const String &query,
                        const String terms[], uint8_t termCount);
void handleIrdbDetailV3(const IrdbEmbeddedIndex &embedded, const String &id);
