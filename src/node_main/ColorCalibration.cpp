#include "ColorCalibration.h"

#include <math.h>

#include "ColorHelpers.h"

namespace color_calib {

void Processor::requestDarkCalibration() {
  darkCalibRequested_ = true;
}

void Processor::sanitizeSettings() {
  settings.clearGateLow = constrain(settings.clearGateLow, 0, CLEAR_PROCESSING_MAX - 2);
  settings.clearGateHigh = constrain(settings.clearGateHigh, settings.clearGateLow + 1, CLEAR_PROCESSING_MAX - 1);
  settings.clearBrightRef = constrain(settings.clearBrightRef, settings.clearGateHigh + 1, CLEAR_PROCESSING_MAX);
  settings.darkCalibSamples = constrain(settings.darkCalibSamples, DARK_CALIB_SAMPLES_MIN, DARK_CALIB_SAMPLES_MAX);
}

void Processor::startDarkCalibration(CRGB& targetColor) {
  darkCalibRequested_ = false;
  darkCalibRunning_ = true;
  darkCalibCollected_ = 0;
  darkCalibAccumR_ = 0;
  darkCalibAccumG_ = 0;
  darkCalibAccumB_ = 0;
  darkCalibAccumC_ = 0;
  latestCorrC_ = 0;
  latestBright_ = 0;
  targetColor = CRGB::Black;
}

void Processor::processRaw(
    uint16_t rawR,
    uint16_t rawG,
    uint16_t rawB,
    uint16_t rawC,
    const float ltc[3],
    CRGB& targetColor,
    uint8_t deadband) {
  sanitizeSettings();

  latestRawR_ = rawR;
  latestRawG_ = rawG;
  latestRawB_ = rawB;
  latestRawC_ = rawC;

  if (darkCalibRequested_ && !darkCalibRunning_) {
    startDarkCalibration(targetColor);
  }

  if (darkCalibRunning_) {
    darkCalibAccumR_ += rawR;
    darkCalibAccumG_ += rawG;
    darkCalibAccumB_ += rawB;
    darkCalibAccumC_ += rawC;
    darkCalibCollected_++;

    latestCorrC_ = 0;
    latestBright_ = 0;
    targetColor = CRGB::Black;

    if (darkCalibCollected_ >= (uint16_t)settings.darkCalibSamples) {
      darkOffsetR_ = darkCalibAccumR_ / darkCalibCollected_;
      darkOffsetG_ = darkCalibAccumG_ / darkCalibCollected_;
      darkOffsetB_ = darkCalibAccumB_ / darkCalibCollected_;
      darkOffsetC_ = darkCalibAccumC_ / darkCalibCollected_;
      darkCalibRunning_ = false;
      darkGateActive_ = true;
    }
    return;
  }

  int32_t corrR = (int32_t)rawR - (int32_t)darkOffsetR_;
  int32_t corrG = (int32_t)rawG - (int32_t)darkOffsetG_;
  int32_t corrB = (int32_t)rawB - (int32_t)darkOffsetB_;
  int32_t corrC = (int32_t)rawC - (int32_t)darkOffsetC_;
  if (corrR < 0) corrR = 0;
  if (corrG < 0) corrG = 0;
  if (corrB < 0) corrB = 0;
  if (corrC < 0) corrC = 0;
  latestCorrC_ = (uint16_t)corrC;

  if (darkGateActive_) {
    if (corrC >= settings.clearGateHigh) darkGateActive_ = false;
  } else {
    if (corrC <= settings.clearGateLow) darkGateActive_ = true;
  }

  uint8_t outR = 0;
  uint8_t outG = 0;
  uint8_t outB = 0;
  latestBright_ = 0;

  if (!darkGateActive_ && corrC > 0) {
    uint32_t rgbSum = (uint32_t)corrR + (uint32_t)corrG + (uint32_t)corrB;
    if (rgbSum > 0) {
      float norm = 255.0f / (float)rgbSum;
      uint8_t baseR = constrain((int)lroundf((float)corrR * norm * ltc[0]), 0, 255);
      uint8_t baseG = constrain((int)lroundf((float)corrG * norm * ltc[1]), 0, 255);
      uint8_t baseB = constrain((int)lroundf((float)corrB * norm * ltc[2]), 0, 255);

      float brightNorm = ((float)corrC - (float)settings.clearGateHigh) / ((float)settings.clearBrightRef - (float)settings.clearGateHigh);
      brightNorm = powf(color_helpers::clamp01(brightNorm), CLEAR_TO_BRIGHT_GAMMA);
      uint8_t bright8 = constrain((int)lroundf(brightNorm * 255.0f), 0, 255);
      if (bright8 > 0 && bright8 < MIN_LIVE_BRIGHTNESS) bright8 = MIN_LIVE_BRIGHTNESS;

      latestBright_ = bright8;
      outR = (uint16_t)baseR * bright8 / 255;
      outG = (uint16_t)baseG * bright8 / 255;
      outB = (uint16_t)baseB * bright8 / 255;
    }
  }

  if (darkGateActive_ || latestBright_ == 0) {
    targetColor = CRGB::Black;
  } else if (latestBright_ <= 24) {
    targetColor.r = outR;
    targetColor.g = outG;
    targetColor.b = outB;
  } else {
    targetColor.r = color_helpers::applyDeadband(targetColor.r, outR, deadband);
    targetColor.g = color_helpers::applyDeadband(targetColor.g, outG, deadband);
    targetColor.b = color_helpers::applyDeadband(targetColor.b, outB, deadband);
  }
}

void Processor::formatRawText(char* out, size_t outSize) const {
  if (!out || outSize == 0) return;
  snprintf(
      out,
      outSize,
      "R:%u G:%u B:%u C:%u",
      latestRawR_,
      latestRawG_,
      latestRawB_,
      latestRawC_);
}

void Processor::formatStatusText(char* out, size_t outSize) const {
  if (!out || outSize == 0) return;

  if (darkCalibRunning_) {
    snprintf(
        out,
        outSize,
        "CAL %u/%d cover sensor",
        darkCalibCollected_,
        settings.darkCalibSamples);
    return;
  }

  snprintf(
      out,
      outSize,
      "%s C:%u B:%u off:%u,%u,%u,%u",
      darkGateActive_ ? "DARK" : "LIVE",
      latestCorrC_,
      latestBright_,
      darkOffsetR_,
      darkOffsetG_,
      darkOffsetB_,
      darkOffsetC_);
}

uint16_t Processor::latestRawC() const {
  return latestRawC_;
}

uint16_t Processor::latestCorrectedC() const {
  return latestCorrC_;
}

bool Processor::darkGateActive() const {
  return darkGateActive_;
}

} // namespace color_calib
