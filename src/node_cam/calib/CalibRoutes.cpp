#include "CalibRoutes.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "CalibPage.h"

namespace calib {
namespace {

constexpr char kJsonMime[] = "application/json; charset=utf-8";

bool findKeyRange(const char* begin, const char* end, const char* key, const char*& keyPos) {
  char token[16];
  int tokenLen = snprintf(token, sizeof(token), "\"%s\"", key);
  if (tokenLen <= 0 || tokenLen >= (int)sizeof(token)) return false;

  for (const char* cur = begin; cur + tokenLen <= end; ++cur) {
    if (memcmp(cur, token, tokenLen) == 0) {
      keyPos = cur;
      return true;
    }
  }
  return false;
}

bool findObjectRange(const char* begin, const char* end, const char* key, const char*& objBegin, const char*& objEnd) {
  const char* keyPos = nullptr;
  if (!findKeyRange(begin, end, key, keyPos)) return false;

  const char* cur = keyPos;
  while (cur < end && *cur != ':') ++cur;
  if (cur >= end) return false;

  while (cur < end && *cur != '{') ++cur;
  if (cur >= end) return false;

  objBegin = cur;
  int depth = 0;
  for (const char* p = cur; p < end; ++p) {
    if (*p == '{') {
      ++depth;
    } else if (*p == '}') {
      --depth;
      if (depth == 0) {
        objEnd = p;
        return true;
      }
    }
  }
  return false;
}

bool parseNumberByKey(const char* begin, const char* end, const char* key, float& outValue) {
  const char* keyPos = nullptr;
  if (!findKeyRange(begin, end, key, keyPos)) return false;

  const char* cur = keyPos;
  while (cur < end && *cur != ':') ++cur;
  if (cur >= end) return false;
  ++cur;

  while (cur < end && isspace((unsigned char)*cur)) ++cur;
  if (cur >= end) return false;

  char* parsedEnd = nullptr;
  double parsed = strtod(cur, &parsedEnd);
  if (parsedEnd == cur || parsedEnd > end) return false;
  if (!isfinite(parsed)) return false;

  outValue = (float)parsed;
  return true;
}

bool parseCornerObject(const char* begin, const char* end, const char* name, Corner& outCorner) {
  const char* objBegin = nullptr;
  const char* objEnd = nullptr;
  if (!findObjectRange(begin, end, name, objBegin, objEnd)) return false;

  return parseNumberByKey(objBegin, objEnd + 1, "x", outCorner.x) &&
         parseNumberByKey(objBegin, objEnd + 1, "y", outCorner.y);
}

bool parseNestedCorners(const char* begin, const char* end, CalibState& state) {
  const char* searchBegin = begin;
  const char* searchEnd = end;

  const char* cornersBegin = nullptr;
  const char* cornersEnd = nullptr;
  if (findObjectRange(begin, end, "corners", cornersBegin, cornersEnd)) {
    searchBegin = cornersBegin;
    searchEnd = cornersEnd + 1;
  }

  return parseCornerObject(searchBegin, searchEnd, "tl", state.tl) &&
         parseCornerObject(searchBegin, searchEnd, "tr", state.tr) &&
         parseCornerObject(searchBegin, searchEnd, "br", state.br) &&
         parseCornerObject(searchBegin, searchEnd, "bl", state.bl);
}

bool parseFlatCorners(const char* begin, const char* end, CalibState& state) {
  return parseNumberByKey(begin, end, "tlx", state.tl.x) &&
         parseNumberByKey(begin, end, "tly", state.tl.y) &&
         parseNumberByKey(begin, end, "trx", state.tr.x) &&
         parseNumberByKey(begin, end, "try", state.tr.y) &&
         parseNumberByKey(begin, end, "brx", state.br.x) &&
         parseNumberByKey(begin, end, "bry", state.br.y) &&
         parseNumberByKey(begin, end, "blx", state.bl.x) &&
         parseNumberByKey(begin, end, "bly", state.bl.y);
}

}  // namespace

CalibRoutes::CalibRoutes(WebServer& server, CalibStore& store, FrameInfoProvider frameInfoProvider)
    : server_(server), store_(store), frameInfoProvider_(frameInfoProvider) {}

void CalibRoutes::begin() {
  server_.on("/calib", HTTP_GET, [this]() { handleCalibPage(); });
  server_.on("/calib/", HTTP_GET, [this]() { handleCalibPage(); });
  server_.on("/calib/state", HTTP_GET, [this]() { handleGetState(); });
  server_.on("/calib/state", HTTP_POST, [this]() { handlePostState(); });
  server_.on("/calib/reset", HTTP_POST, [this]() { handleReset(); });
}

void CalibRoutes::handleCalibPage() {
  server_.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  server_.send_P(200, "text/html; charset=utf-8", CALIB_PAGE_HTML);
}

void CalibRoutes::handleGetState() {
  sendJson(200, makeStateJson());
}

void CalibRoutes::handlePostState() {
  if (!server_.hasArg("plain")) {
    sendError(400, F("Missing JSON body"));
    return;
  }

  CalibState incoming = CalibStore::defaults();
  if (!parseStateJson(server_.arg("plain"), incoming)) {
    sendError(400, F("Invalid calibration JSON"));
    return;
  }

  if (!store_.update(incoming)) {
    sendError(400, F("Invalid numeric values"));
    return;
  }

  if (!store_.save()) {
    sendError(500, F("NVS write failed"));
    return;
  }

  sendJson(200, makeStateJson());
}

void CalibRoutes::handleReset() {
  if (!store_.resetToDefaults()) {
    sendError(500, F("NVS reset failed"));
    return;
  }
  sendJson(200, makeStateJson());
}

bool CalibRoutes::parseStateJson(const String& body, CalibState& outState) const {
  const char* begin = body.c_str();
  const char* end = begin + body.length();
  if (begin >= end) return false;

  CalibState parsed = CalibStore::defaults();
  bool ok = parseNestedCorners(begin, end, parsed);
  if (!ok) {
    ok = parseFlatCorners(begin, end, parsed);
  }
  if (!ok || !CalibStore::isFinite(parsed)) return false;

  CalibStore::sanitize(parsed);
  outState = parsed;
  return true;
}

String CalibRoutes::makeStateJson() const {
  const CalibState& s = store_.state();
  FrameInfo frame;
  if (frameInfoProvider_) frame = frameInfoProvider_();

  String out;
  out.reserve(320);
  out += F("{\"frame_w\":");
  out += frame.width;
  out += F(",\"frame_h\":");
  out += frame.height;
  out += F(",\"corners\":{");

  out += F("\"tl\":{\"x\":");
  out += String(s.tl.x, 6);
  out += F(",\"y\":");
  out += String(s.tl.y, 6);
  out += F("},");

  out += F("\"tr\":{\"x\":");
  out += String(s.tr.x, 6);
  out += F(",\"y\":");
  out += String(s.tr.y, 6);
  out += F("},");

  out += F("\"br\":{\"x\":");
  out += String(s.br.x, 6);
  out += F(",\"y\":");
  out += String(s.br.y, 6);
  out += F("},");

  out += F("\"bl\":{\"x\":");
  out += String(s.bl.x, 6);
  out += F(",\"y\":");
  out += String(s.bl.y, 6);
  out += F("}}}");

  return out;
}

void CalibRoutes::sendJson(int statusCode, const String& body) const {
  server_.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  server_.send(statusCode, kJsonMime, body);
}

void CalibRoutes::sendError(int statusCode, const __FlashStringHelper* message) const {
  String out;
  out.reserve(96);
  out += F("{\"error\":\"");
  out += String(message);
  out += F("\"}");
  sendJson(statusCode, out);
}

}  // namespace calib
