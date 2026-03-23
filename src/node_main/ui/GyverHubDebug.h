#pragma once

#include <GyverHub.h>

#include "../sensors/SensorRing.h"

// GyverHub presenter for multi-sensor ambilight debug widgets.
class GyverHubDebugUi {
 public:
  explicit GyverHubDebugUi(sensor_ring::SensorRing& sensors);

  void attach(GyverHub& hub);
  void update();

  // Returns true while the LED test-chase mode is active.
  bool isTestMode() const { return testMode_; }

 private:
  static void buildThunk(gh::Builder& b);
  void build(gh::Builder& b);
  void syncLocalState();

  sensor_ring::SensorRing& sensors_;
  GyverHub* hub_ = nullptr;

  bool testMode_ = true;  // starts in test mode so the strip is visible immediately

  uint32_t colorHex_[sensor_ring::kSensorCount];
  char diagText_[256];

  uint32_t sentColorHex_[sensor_ring::kSensorCount];
  char sentDiagText_[256];

  static GyverHubDebugUi* instance_;
};
