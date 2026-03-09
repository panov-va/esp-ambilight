#pragma once

#include <Arduino.h>
#include <WebServer.h>

#include "CalibState.h"

namespace calib {

struct FrameInfo {
  FrameInfo(uint16_t widthValue = 640, uint16_t heightValue = 480)
      : width(widthValue), height(heightValue) {}

  uint16_t width;
  uint16_t height;
};

using FrameInfoProvider = FrameInfo (*)();

// Registers /calib endpoints and maps HTTP payloads to CalibStore.
class CalibRoutes {
 public:
  CalibRoutes(WebServer& server, CalibStore& store, FrameInfoProvider frameInfoProvider);

  void begin();

 private:
  void handleCalibPage();
  void handleGetState();
  void handlePostState();
  void handleReset();

  bool parseStateJson(const String& body, CalibState& outState) const;
  String makeStateJson() const;

  void sendJson(int statusCode, const String& body) const;
  void sendError(int statusCode, const __FlashStringHelper* message) const;

  WebServer& server_;
  CalibStore& store_;
  FrameInfoProvider frameInfoProvider_;
};

}  // namespace calib
