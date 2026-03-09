#pragma once

#include <Arduino.h>

namespace calib {

struct Corner {
  Corner(float xValue = 0.0f, float yValue = 0.0f) : x(xValue), y(yValue) {}

  float x;
  float y;
};

struct CalibState {
  CalibState() : tl(0.0f, 0.0f), tr(1.0f, 0.0f), br(1.0f, 1.0f), bl(0.0f, 1.0f) {}

  Corner tl;
  Corner tr;
  Corner br;
  Corner bl;
};

// Owns calibration state and persists it in NVS (Preferences).
class CalibStore {
 public:
  CalibStore() = default;

  // Loads state from NVS; writes defaults if there is no saved calibration.
  bool begin();

  const CalibState& state() const;

  // Rejects NaN/Inf, clamps to [0..1], keeps value in RAM.
  bool update(const CalibState& nextState);

  // Persists current RAM state to NVS.
  bool save();

  // Resets to default corners and persists them.
  bool resetToDefaults();

  static CalibState defaults();
  static void sanitize(CalibState& state);
  static bool isFinite(const CalibState& state);

 private:
  bool hasSavedState_ = false;
  CalibState state_;
};

}  // namespace calib
