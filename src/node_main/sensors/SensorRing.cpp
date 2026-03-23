#include "SensorRing.h"

#include <string.h>

#include "../ColorHelpers.h"

namespace sensor_ring {

namespace {
constexpr uint8_t kTcs34725Address = 0x29;
}

const uint8_t kDefaultTcaChannelBySensor[kSensorCount] = {0, 1, 2, 3, 4, 5, 6, 7};
const char* const kSensorNames[kSensorCount] = {
    "Bottom",
    "Bottom Left",
    "Left",
    "Top Left",
    "Top",
    "Top Right",
    "Right",
    "Bottom Right"};

SensorRing::SensorRing(Tca9548a& mux, Adafruit_TCS34725& tcs)
    : mux_(mux), tcs_(tcs), sharedSettings_(), ltc_{1.0f, 0.95f, 0.75f} {
  for (uint8_t i = 0; i < kSensorCount; i++) {
    channelBySensor_[i] = kDefaultTcaChannelBySensor[i];
    initialized_[i] = false;
    lastInitRetryMs_[i] = 0;
    smoothR_[i] = 0.0f;
    smoothG_[i] = 0.0f;
    smoothB_[i] = 0.0f;
    results_[i].channel = channelBySensor_[i];
  }
}

bool SensorRing::begin() {
  Serial.printf("TCA9548A addr: 0x%02X\n", mux_.address());
  for (uint8_t i = 0; i < kSensorCount; i++) {
    Serial.printf(
        "Sensor %u (%s) -> TCA channel %u\n",
        (unsigned)(i + 1),
        kSensorNames[i],
        (unsigned)channelBySensor_[i]);
  }

  if (!mux_.begin()) {
    Serial.println("TCA9548A not responding");
    for (uint8_t i = 0; i < kSensorCount; i++) {
      setError(i, "TCA not found", false);
      initialized_[i] = false;
    }
    return false;
  }

  bool atLeastOneSensor = false;
  const uint32_t startMs = millis();
  for (uint8_t i = 0; i < kSensorCount; i++) {
    initialized_[i] = initSensor(i, true);
    if (initialized_[i]) atLeastOneSensor = true;
    lastInitRetryMs_[i] = startMs;
  }
  return atLeastOneSensor;
}

void SensorRing::tick(uint32_t nowMs) {
  if ((uint32_t)(nowMs - lastReadMs_) >= readIntervalMs_) {
    lastReadMs_ = nowMs;
    const uint8_t sensorIndex = nextSensorIndex_;
    nextSensorIndex_ = (uint8_t)((nextSensorIndex_ + 1) % kSensorCount);
    readSensor(sensorIndex, nowMs);
  }

  if ((uint32_t)(nowMs - lastSmoothMs_) >= smoothIntervalMs_) {
    lastSmoothMs_ = nowMs;
    smoothAll();
  }
}

void SensorRing::setChannelMapping(const uint8_t (&mapping)[kSensorCount]) {
  for (uint8_t i = 0; i < kSensorCount; i++) {
    channelBySensor_[i] = mapping[i];
    results_[i].channel = mapping[i];
  }
}

uint8_t SensorRing::channelBySensor(uint8_t sensorIndex) const {
  if (sensorIndex >= kSensorCount) return 0;
  return channelBySensor_[sensorIndex];
}

const SensorResult& SensorRing::result(uint8_t sensorIndex) const {
  static SensorResult emptyResult;
  if (sensorIndex >= kSensorCount) return emptyResult;
  return results_[sensorIndex];
}

color_calib::Settings& SensorRing::settings() {
  return sharedSettings_;
}

const color_calib::Settings& SensorRing::settings() const {
  return sharedSettings_;
}

void SensorRing::requestDarkCalibrationAll() {
  for (uint8_t i = 0; i < kSensorCount; i++) {
    processors_[i].requestDarkCalibration();
  }
}

void SensorRing::setReadInterval(uint32_t intervalMs) {
  readIntervalMs_ = intervalMs;
}

void SensorRing::setSmoothInterval(uint32_t intervalMs) {
  smoothIntervalMs_ = intervalMs;
}

void SensorRing::setSmoothAlpha(float alpha) {
  smoothAlpha_ = color_helpers::clamp01(alpha);
}

void SensorRing::setDeadband(uint8_t deadband) {
  deadband_ = deadband;
}

void SensorRing::setLtc(const float ltc[3]) {
  if (!ltc) return;
  ltc_[0] = ltc[0];
  ltc_[1] = ltc[1];
  ltc_[2] = ltc[2];
}

bool SensorRing::initSensor(uint8_t sensorIndex, bool logResult) {
  if (sensorIndex >= kSensorCount) return false;

  const uint8_t channel = channelBySensor_[sensorIndex];
  if (!mux_.selectChannel(channel)) {
    setError(sensorIndex, "TCA select failed", logResult);
    return false;
  }

  if (!probeCurrentSensor()) {
    setError(sensorIndex, "TCS not found", logResult);
    return false;
  }

  if (!tcs_.begin()) {
    setError(sensorIndex, "TCS init failed", logResult);
    return false;
  }

  processors_[sensorIndex].settings = sharedSettings_;
  results_[sensorIndex].online = true;
  results_[sensorIndex].hasData = false;
  results_[sensorIndex].targetColor = CRGB::Black;
  results_[sensorIndex].displayedColor = CRGB::Black;
  snprintf(results_[sensorIndex].rawText, sizeof(results_[sensorIndex].rawText), "R:- G:- B:- C:-");
  snprintf(results_[sensorIndex].statusText, sizeof(results_[sensorIndex].statusText), "OK init");
  smoothR_[sensorIndex] = 0.0f;
  smoothG_[sensorIndex] = 0.0f;
  smoothB_[sensorIndex] = 0.0f;

  if (logResult) {
    Serial.printf(
        "Sensor %u (%s) ch%u: init OK\n",
        (unsigned)(sensorIndex + 1),
        kSensorNames[sensorIndex],
        (unsigned)channel);
  }

  return true;
}

bool SensorRing::probeCurrentSensor() {
  mux_.wire().beginTransmission(kTcs34725Address);
  return mux_.wire().endTransmission() == 0;
}

void SensorRing::readSensor(uint8_t sensorIndex, uint32_t nowMs) {
  if (sensorIndex >= kSensorCount) return;

  if (!initialized_[sensorIndex]) {
    if ((uint32_t)(nowMs - lastInitRetryMs_[sensorIndex]) < initRetryIntervalMs_) {
      return;
    }
    lastInitRetryMs_[sensorIndex] = nowMs;
    initialized_[sensorIndex] = initSensor(sensorIndex, true);
    return;
  }

  const uint8_t channel = channelBySensor_[sensorIndex];
  if (!mux_.selectChannel(channel)) {
    initialized_[sensorIndex] = false;
    setError(sensorIndex, "TCA select failed", true);
    return;
  }

  if (!probeCurrentSensor()) {
    initialized_[sensorIndex] = false;
    setError(sensorIndex, "TCS no response", true);
    return;
  }

  uint16_t rawR = 0;
  uint16_t rawG = 0;
  uint16_t rawB = 0;
  uint16_t rawC = 0;
  tcs_.getRawData(&rawR, &rawG, &rawB, &rawC);

  processors_[sensorIndex].settings = sharedSettings_;
  processors_[sensorIndex].processRaw(rawR, rawG, rawB, rawC, ltc_, results_[sensorIndex].targetColor, deadband_);
  sharedSettings_ = processors_[sensorIndex].settings;
  processors_[sensorIndex].formatRawText(results_[sensorIndex].rawText, sizeof(results_[sensorIndex].rawText));
  processors_[sensorIndex].formatStatusText(results_[sensorIndex].statusText, sizeof(results_[sensorIndex].statusText));

  results_[sensorIndex].online = true;
  results_[sensorIndex].hasData = true;
}

void SensorRing::smoothAll() {
  for (uint8_t i = 0; i < kSensorCount; i++) {
    CRGB next;
    next.r = color_helpers::smoothStep(smoothR_[i], results_[i].targetColor.r, smoothAlpha_);
    next.g = color_helpers::smoothStep(smoothG_[i], results_[i].targetColor.g, smoothAlpha_);
    next.b = color_helpers::smoothStep(smoothB_[i], results_[i].targetColor.b, smoothAlpha_);
    results_[i].displayedColor = next;
  }
}

void SensorRing::setError(uint8_t sensorIndex, const char* message, bool logError) {
  if (sensorIndex >= kSensorCount) return;

  results_[sensorIndex].online = false;
  results_[sensorIndex].hasData = false;
  results_[sensorIndex].targetColor = CRGB::Black;
  results_[sensorIndex].displayedColor = CRGB::Black;
  smoothR_[sensorIndex] = 0.0f;
  smoothG_[sensorIndex] = 0.0f;
  smoothB_[sensorIndex] = 0.0f;

  snprintf(results_[sensorIndex].statusText, sizeof(results_[sensorIndex].statusText), "ERR %s", message ? message : "unknown");
  snprintf(results_[sensorIndex].rawText, sizeof(results_[sensorIndex].rawText), "R:- G:- B:- C:-");

  if (logError) {
    Serial.printf(
        "Sensor %u (%s) ch%u: %s\n",
        (unsigned)(sensorIndex + 1),
        kSensorNames[sensorIndex],
        (unsigned)channelBySensor_[sensorIndex],
        message ? message : "unknown error");
  }
}

} // namespace sensor_ring
