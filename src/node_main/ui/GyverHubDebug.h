#pragma once

#include <GyverHub.h>

#include "../StripSettings.h"
#include "../sensors/SensorRing.h"

// GyverHub presenter for multi-sensor ambilight debug widgets.
class GyverHubDebugUi {
 public:
  GyverHubDebugUi(sensor_ring::SensorRing& sensors, StripSettings& stripSettings);

  void attach(GyverHub& hub);
  void update();

  // Returns true while the LED test/aurora mode is active.
  bool isTestMode() const { return testMode_; }

 private:
  static void buildThunk(gh::Builder& b);
  void build(gh::Builder& b);
  void syncLocalState();

  sensor_ring::SensorRing& sensors_;
  StripSettings& stripSettings_;
  GyverHub* hub_ = nullptr;

  bool testMode_ = true;  // starts in test mode so the strip is visible immediately

  uint32_t colorHex_[sensor_ring::kSensorCount];
  char diagText_[256];

  uint32_t sentColorHex_[sensor_ring::kSensorCount];
  char sentDiagText_[256];

  // Shadow for change detection — used to trigger NVS save.
  StripSettings prevSettings_;

  static GyverHubDebugUi* instance_;
};
