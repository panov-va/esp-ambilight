#pragma once

#include <Arduino.h>
#include <FastLED.h>

namespace color_calib {

constexpr float CLEAR_TO_BRIGHT_GAMMA = 1.0f;
constexpr uint16_t CLEAR_PROCESSING_MAX = 12000;
constexpr int CLEAR_GATE_LOW_DEFAULT = 8;
constexpr int CLEAR_GATE_HIGH_DEFAULT = 20;
constexpr int CLEAR_BRIGHT_REF_DEFAULT = 500;
constexpr uint8_t MIN_LIVE_BRIGHTNESS = 8;
constexpr int DARK_CALIB_SAMPLES_DEFAULT = 24;
constexpr int DARK_CALIB_SAMPLES_MIN = 4;
constexpr int DARK_CALIB_SAMPLES_MAX = 120;

struct Settings {
  int clearGateLow = CLEAR_GATE_LOW_DEFAULT;
  int clearGateHigh = CLEAR_GATE_HIGH_DEFAULT;
  int clearBrightRef = CLEAR_BRIGHT_REF_DEFAULT;
  int darkCalibSamples = DARK_CALIB_SAMPLES_DEFAULT;
};

class Processor {
 public:
  Settings settings;

  void requestDarkCalibration();
  void processRaw(
      uint16_t rawR,
      uint16_t rawG,
      uint16_t rawB,
      uint16_t rawC,
      const float ltc[3],
      CRGB& targetColor,
      uint8_t deadband);

  void formatRawText(char* out, size_t outSize) const;
  void formatStatusText(char* out, size_t outSize) const;

  uint16_t latestRawC() const;
  uint16_t latestCorrectedC() const;
  bool darkGateActive() const;

 private:
  bool darkGateActive_ = true;
  bool darkCalibRequested_ = false;
  bool darkCalibRunning_ = false;

  uint16_t darkCalibCollected_ = 0;
  uint32_t darkCalibAccumR_ = 0;
  uint32_t darkCalibAccumG_ = 0;
  uint32_t darkCalibAccumB_ = 0;
  uint32_t darkCalibAccumC_ = 0;

  uint16_t darkOffsetR_ = 0;
  uint16_t darkOffsetG_ = 0;
  uint16_t darkOffsetB_ = 0;
  uint16_t darkOffsetC_ = 0;

  uint16_t latestRawR_ = 0;
  uint16_t latestRawG_ = 0;
  uint16_t latestRawB_ = 0;
  uint16_t latestRawC_ = 0;
  uint16_t latestCorrC_ = 0;
  uint8_t latestBright_ = 0;

  void sanitizeSettings();
  void startDarkCalibration(CRGB& targetColor);
};

} // namespace color_calib

