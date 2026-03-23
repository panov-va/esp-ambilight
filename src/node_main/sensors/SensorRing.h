#pragma once

#include <Adafruit_TCS34725.h>
#include <Arduino.h>
#include <FastLED.h>

#include "../ColorCalibration.h"
#include "../i2c/Tca9548a.h"

namespace sensor_ring {

constexpr uint8_t kSensorCount = 8;
extern const uint8_t kDefaultTcaChannelBySensor[kSensorCount];
extern const char* const kSensorNames[kSensorCount];

struct SensorResult {
  CRGB targetColor = CRGB::Black;
  CRGB displayedColor = CRGB::Black;
  bool online = false;
  bool hasData = false;
  uint8_t channel = 0;
  char rawText[64] = "R:- G:- B:- C:-";
  char statusText[80] = "INIT";
};

// Owns 8 logical sensors (index order is fixed for UI), multiplexed through one TCS34725 driver instance.
class SensorRing {
 public:
  SensorRing(Tca9548a& mux, Adafruit_TCS34725& tcs);

  bool begin();
  void tick(uint32_t nowMs);

  void setChannelMapping(const uint8_t (&mapping)[kSensorCount]);
  uint8_t channelBySensor(uint8_t sensorIndex) const;
  const SensorResult& result(uint8_t sensorIndex) const;

  color_calib::Settings& settings();
  const color_calib::Settings& settings() const;
  void requestDarkCalibrationAll();

  void setReadInterval(uint32_t intervalMs);
  void setSmoothInterval(uint32_t intervalMs);
  void setSmoothAlpha(float alpha);
  void setDeadband(uint8_t deadband);
  void setLtc(const float ltc[3]);

 private:
  bool initSensor(uint8_t sensorIndex, bool logResult);
  bool probeCurrentSensor();
  void readSensor(uint8_t sensorIndex, uint32_t nowMs);
  void smoothAll();
  void setError(uint8_t sensorIndex, const char* message, bool logError);

  Tca9548a& mux_;
  Adafruit_TCS34725& tcs_;

  uint8_t channelBySensor_[kSensorCount];
  color_calib::Processor processors_[kSensorCount];
  SensorResult results_[kSensorCount];
  bool initialized_[kSensorCount];
  uint32_t lastInitRetryMs_[kSensorCount];
  float smoothR_[kSensorCount];
  float smoothG_[kSensorCount];
  float smoothB_[kSensorCount];

  color_calib::Settings sharedSettings_;
  float ltc_[3];
  uint8_t deadband_ = 2;

  uint8_t nextSensorIndex_ = 0;
  uint32_t lastReadMs_ = 0;
  uint32_t lastSmoothMs_ = 0;
  uint32_t readIntervalMs_ = 20;
  uint32_t smoothIntervalMs_ = 16;
  float smoothAlpha_ = 0.28f;
  uint32_t initRetryIntervalMs_ = 1000;
};

} // namespace sensor_ring
