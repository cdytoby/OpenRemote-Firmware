#include "irdb/irdb_search.h"

#include <Arduino.h>
#include <SD.h>
#include <WebServer.h>
#include <ctype.h>

#include "irdb/irdb_index_scanner.h"
#include "irdb/irdb_metadata.h"
#include "irdb/irdb_v3_search.h"
#include "storage/sd_card.h"
#include "web/web_request.h"
#include "web/web_server.h"

String normalizedSearchText(String value) {
  value.trim();
  value.toLowerCase();
  return value;
}

static bool lineMatchesSearchTerms(const String &line, const String terms[], uint8_t termCount) {
  if (!termCount) return false;
  String haystack = line;
  haystack.toLowerCase();
  for (uint8_t i = 0; i < termCount; i++) {
    if (terms[i].length() && haystack.indexOf(terms[i]) < 0) return false;
  }
  return true;
}

void handleIrdbSearch() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  IrdbEmbeddedIndex embedded;
  bool useEmbedded = readIrdbEmbeddedIndex(embedded);
  if (!useEmbedded && (!sdReady || !SD.exists(IRDB_SEARCH_INDEX_PATH))) {
    sendJson(404, "{\"ok\":false,\"error\":\"Copy OpenRemote.irdb to /irdb on the SD card - build it with OpenRemote Studio\"}");
    return;
  }

  String query = normalizedSearchText(webServer.arg("q"));
  if (query.length() < 2) {
    sendJson(200, "{\"ok\":true,\"results\":[],\"shown\":0,\"total\":0,\"message\":\"Type at least 2 characters\"}");
    return;
  }

  String terms[5];
  uint8_t termCount = 0;
  int start = 0;
  while (start < (int)query.length() && termCount < 5) {
    int space = query.indexOf(' ', start);
    if (space < 0) space = query.length();
    String term = query.substring(start, space);
    term.trim();
    if (term.length()) terms[termCount++] = term;
    start = space + 1;
  }

  if (useEmbedded && embedded.formatVersion >= 3) {
    handleIrdbSearchV3(embedded, query, terms, termCount);
    return;
  }

  // Bounded to the search section when reading the embedded copy; the detail
  // section follows it immediately with no separator of its own.
  IrdbIndexScanner scanner;
  String indexPath = useEmbedded ? String(IRDB_PATH) : String(IRDB_SEARCH_INDEX_PATH);
  uint64_t from = useEmbedded ? embedded.searchOffset : 0;
  uint64_t span = embedded.searchLength;
  if (!useEmbedded) {
    File probe = SD.open(indexPath, FILE_READ);
    if (!probe) {
      sendJson(500, "{\"ok\":false,\"error\":\"Could not open the IRDB search index\"}");
      return;
    }
    span = (uint64_t)probe.size();
    probe.close();
  }
  if (!scanner.begin(indexPath, from, span)) {
    scanner.end();
    sendJson(500, "{\"ok\":false,\"error\":\"Could not open the IRDB search index\"}");
    return;
  }

  const uint8_t maxResults = IRDB_SEARCH_MAX_RESULTS;
  uint32_t total = 0;
  uint8_t shown = 0;
  uint32_t lines = 0;
  unsigned long startedMs = millis();
  unsigned long lastYieldMs = startedMs;

  webServer.sendHeader("Cache-Control", "no-store");
  webServer.setContentLength(CONTENT_LENGTH_UNKNOWN);
  webServer.send(200, "application/json", "");
  webServer.sendContent("{\"ok\":true,\"results\":[");

  String line;
  while (scanner.nextLine(line)) {
    line.trim();
    lines++;
    if (line.length() && lineMatchesSearchTerms(line, terms, termCount)) {
      total++;
      if (shown < maxResults) {
        if (shown) webServer.sendContent(",");
        webServer.sendContent(line);
        shown++;
      }
    }
    unsigned long now = millis();
    if (now - lastYieldMs >= 10UL) {
      lastYieldMs = now;
      delay(1);
    }
  }
  scanner.end();
  Serial.printf("IRDB search: \"%s\" scanned %lu entries in %lu ms, %lu match(es)\n",
                query.c_str(), (unsigned long)lines,
                (unsigned long)(millis() - startedMs), (unsigned long)total);

  webServer.sendContent("],\"shown\":");
  webServer.sendContent(String(shown));
  webServer.sendContent(",\"total\":");
  webServer.sendContent(String((unsigned long)total));
  webServer.sendContent(",\"limit\":");
  webServer.sendContent(String(maxResults));
  webServer.sendContent(",\"scanned\":");
  webServer.sendContent(String(lines));
  webServer.sendContent("}");
  webServer.sendContent("");
  Serial.printf("IRDB search \"%s\": %u/%lu shown from %lu index lines (%s)\n",
                query.c_str(), (unsigned)shown, (unsigned long)total, (unsigned long)lines,
                useEmbedded ? "embedded in OpenRemote.irdb" : "/irdb/search.jsonl");
}

void handleIrdbDetail() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  IrdbEmbeddedIndex embedded;
  bool useEmbedded = readIrdbEmbeddedIndex(embedded) && embedded.detailLength > 0;
  if (!useEmbedded && (!sdReady || !SD.exists(IRDB_DETAIL_DIR))) {
    sendJson(404, "{\"ok\":false,\"error\":\"Copy OpenRemote.irdb to /irdb on the SD card - build it with OpenRemote Studio\"}");
    return;
  }

  String id = webServer.arg("id");
  id.trim();
  if (!id.length()) {
    sendJson(400, "{\"ok\":false,\"error\":\"Missing device id\"}");
    return;
  }
  for (uint16_t i = 0; i < id.length(); i++) {
    char c = id[i];
    if (!isalnum((unsigned char)c) && c != '_' && c != '-') {
      sendJson(400, "{\"ok\":false,\"error\":\"Invalid device id\"}");
      return;
    }
  }
  if (useEmbedded && embedded.formatVersion >= 3) {
    handleIrdbDetailV3(embedded, id);
    return;
  }
  if (useEmbedded) {
    IrdbIndexScanner scanner;
    if (!scanner.begin(IRDB_PATH, embedded.searchOffset, embedded.searchLength)) {
      scanner.end();
      sendJson(500, "{\"ok\":false,\"error\":\"Could not read the embedded IRDB index\"}");
      return;
    }
    File &file = scanner.file;
    // The id is matched against the line's own "id" field rather than anywhere
    // in the line, so a device whose model text happens to contain another
    // device's id cannot be served by mistake.
    String needle = String("\"id\":\"") + id + "\"";
    uint64_t offset = 0;
    uint64_t length = 0;
    bool found = false;
    unsigned long lastYieldMs = millis();
    String line;
    while (scanner.nextLine(line)) {
      if (line.indexOf(needle) >= 0) {
        int at = line.lastIndexOf("\"o\":");
        int lengthAt = line.lastIndexOf("\"l\":");
        if (at >= 0 && lengthAt >= 0) {
          offset = (uint64_t)strtoull(line.c_str() + at + 4, nullptr, 10);
          length = (uint64_t)strtoull(line.c_str() + lengthAt + 4, nullptr, 10);
          found = length > 0 && offset + length <= embedded.detailLength;
        }
        break;
      }
      unsigned long now = millis();
      if (now - lastYieldMs >= 10UL) { lastYieldMs = now; delay(1); }
    }
    if (!found) {
      scanner.end();
      sendJson(404, "{\"ok\":false,\"error\":\"Device not found in the embedded IRDB index\"}");
      return;
    }
    if (!file.seek((uint32_t)(embedded.detailOffset + offset))) {
      scanner.end();
      sendJson(500, "{\"ok\":false,\"error\":\"Could not seek to the device record\"}");
      return;
    }
    webServer.sendHeader("Cache-Control", "no-store");
    webServer.setContentLength((size_t)length);
    webServer.send(200, "application/json", "");
    uint8_t chunk[512];
    uint64_t remaining = length;
    while (remaining) {
      size_t want = (size_t)min<uint64_t>(remaining, sizeof(chunk));
      int got = file.read(chunk, want);
      if (got <= 0) break;
      webServer.sendContent((const char *)chunk, (size_t)got);
      remaining -= (uint64_t)got;
      delay(0);
    }
    // scanner.end(), not file.close(): `file` is a reference into the scanner,
    // so closing it alone would leak the scanner's 64KB buffer on every single
    // device lookup.
    scanner.end();
    Serial.printf("IRDB detail \"%s\": %lu bytes from the embedded index\n",
                  id.c_str(), (unsigned long)length);
    return;
  }

  String prefix = id.substring(0, id.length() >= 2 ? 2 : id.length());
  String path = String(IRDB_DETAIL_DIR) + "/" + prefix + "/" + id + ".json";
  File file = SD.open(path, FILE_READ);
  if (!file) {
    sendJson(404, "{\"ok\":false,\"error\":\"Device detail file not found\"}");
    return;
  }

  webServer.sendHeader("Cache-Control", "no-store");
  webServer.streamFile(file, "application/json");
  file.close();
  Serial.printf("IRDB detail \"%s\": %s\n", id.c_str(), path.c_str());
}
