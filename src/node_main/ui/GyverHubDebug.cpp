#include "GyverHubDebug.h"

#include <string.h>

#include <GyverHubSettings.h>

#include "../StripSettings.h"

namespace {

const char* const kColorWidgetIds[sensor_ring::kSensorCount] = {
    "sensor_1_color",
    "sensor_2_color",
    "sensor_3_color",
    "sensor_4_color",
    "sensor_5_color",
    "sensor_6_color",
    "sensor_7_color",
    "sensor_8_color"};

constexpr const char* kDiagWidgetId = "sensor_diag";
constexpr const char* kTvCenterWidgetId = "tv_center";

const char* const kSensorUiLabels[sensor_ring::kSensorCount] = {
    "1 B",
    "2 BL",
    "3 L",
    "4 TL",
    "5 T",
    "6 TR",
    "7 R",
    "8 BR"};

} // namespace

GyverHubDebugUi* GyverHubDebugUi::instance_ = nullptr;

GyverHubDebugUi::GyverHubDebugUi(sensor_ring::SensorRing& sensors,
                                  StripSettings& stripSettings)
    : sensors_(sensors), stripSettings_(stripSettings) {
  for (uint8_t i = 0; i < sensor_ring::kSensorCount; i++) {
    colorHex_[i] = gh::Color(0, 0, 0).getHEX();
    sentColorHex_[i] = 0xFFFFFFFFu;
  }
  diagText_[0] = '\0';
  sentDiagText_[0] = '\0';
  prevSettings_ = stripSettings_;
}

void GyverHubDebugUi::attach(GyverHub& hub) {
  hub_ = &hub;
  instance_ = this;
  hub_->onBuild(buildThunk);
}

void GyverHubDebugUi::update() {
  if (!hub_) return;

  syncLocalState();

  for (uint8_t i = 0; i < sensor_ring::kSensorCount; i++) {
    if (colorHex_[i] != sentColorHex_[i]) {
      hub_->update(kColorWidgetIds[i]).color(colorHex_[i]);
      sentColorHex_[i] = colorHex_[i];
    }
  }
  if (strcmp(diagText_, sentDiagText_) != 0) {
    hub_->update(kDiagWidgetId).value(diagText_);
    strncpy(sentDiagText_, diagText_, sizeof(sentDiagText_) - 1);
    sentDiagText_[sizeof(sentDiagText_) - 1] = '\0';
  }

  // Persist settings to NVS if anything changed via the UI.
  if (stripSettings_.brightness != prevSettings_.brightness ||
      stripSettings_.hueShift   != prevSettings_.hueShift   ||
      stripSettings_.saturation != prevSettings_.saturation ||
      stripSettings_.stripOn    != prevSettings_.stripOn) {
    strip_settings::save(stripSettings_);
    prevSettings_ = stripSettings_;
  }
}

void GyverHubDebugUi::buildThunk(gh::Builder& b) {
  if (instance_) {
    instance_->build(b);
  }
}

void GyverHubDebugUi::build(gh::Builder& b) {
  auto& settings = sensors_.settings();

  b.Title(GH_TITLE_TEXT);

  // ── Strip controls ──────────────────────────────────────────────────────
  if (b.beginRow()) {
    b.Switch_(GH_WIDGET_STRIP_TEST_MODE_ID, &testMode_).label("Test (aurora)").size(2);
    b.Switch_(GH_WIDGET_STRIP_ON_ID, &stripSettings_.stripOn).label("Strip on").size(1);
    b.endRow();
  }

  // ── Calibration sliders ─────────────────────────────────────────────────
  if (b.beginRow()) {
    b.Slider_(GH_WIDGET_BRIGHTNESS_ID, &stripSettings_.brightness)
        .label("Brightness")
        .range(10, 255, 1)
        .size(3);
    b.endRow();
  }
  if (b.beginRow()) {
    b.Slider_(GH_WIDGET_HUE_SHIFT_ID, &stripSettings_.hueShift)
        .label("Hue shift")
        .range(-127, 127, 1)
        .size(3);
    b.endRow();
  }
  if (b.beginRow()) {
    b.Slider_(GH_WIDGET_SATURATION_ID, &stripSettings_.saturation)
        .label("Saturation")
        .range(0, 255, 1)
        .size(3);
    b.endRow();
  }
  if (b.beginRow()) {
    if (b.Button_(GH_WIDGET_RESET_CALIB_ID).label("Reset calibration").size(3).click()) {
      strip_settings::resetCalib(stripSettings_);
      prevSettings_ = stripSettings_;
    }
    b.endRow();
  }

  // ── Sensor gate / dark calibration ──────────────────────────────────────
  if (b.beginRow()) {
    b.Spinner_(GH_WIDGET_GATE_LOW_ID, &settings.clearGateLow)
        .label("Gate low")
        .range(0, color_calib::CLEAR_PROCESSING_MAX, 1)
        .size(1);
    b.Spinner_(GH_WIDGET_GATE_HIGH_ID, &settings.clearGateHigh)
        .label("Gate high")
        .range(1, color_calib::CLEAR_PROCESSING_MAX, 1)
        .size(1);
    b.Spinner_(GH_WIDGET_BRIGHT_REF_ID, &settings.clearBrightRef)
        .label("Bright ref")
        .range(2, color_calib::CLEAR_PROCESSING_MAX, 1)
        .size(1);
    b.endRow();
  }

  if (b.beginRow()) {
    b.Spinner_(GH_WIDGET_CALIB_SAMPLES_ID, &settings.darkCalibSamples).label("Calib N").range(
        color_calib::DARK_CALIB_SAMPLES_MIN,
        color_calib::DARK_CALIB_SAMPLES_MAX,
        1).size(1);
    if (b.Button_(GH_WIDGET_DARK_CALIB_ID).label("Calibrate dark all").size(2).click()) {
      sensors_.requestDarkCalibrationAll();
    }
    b.endRow();
  }

  // ── Sensor color layout (TV shape) ──────────────────────────────────────
  // Top row:    4 TL, 5 T, 6 TR
  // Middle row: 3 L,  TV,  7 R
  // Bottom row: 2 BL, 1 B, 8 BR
  if (b.beginRow()) {
    b.Button_(kColorWidgetIds[3]).label(kSensorUiLabels[3]).disabled().color(colorHex_[3]).size(1).square();
    b.Button_(kColorWidgetIds[4]).label(kSensorUiLabels[4]).disabled().color(colorHex_[4]).size(1).square();
    b.Button_(kColorWidgetIds[5]).label(kSensorUiLabels[5]).disabled().color(colorHex_[5]).size(1).square();
    b.endRow();
  }
  if (b.beginRow()) {
    b.Button_(kColorWidgetIds[2]).label(kSensorUiLabels[2]).disabled().color(colorHex_[2]).size(1).square();
    b.Label_(kTvCenterWidgetId, "TV").label("Layout").size(1).square();
    b.Button_(kColorWidgetIds[6]).label(kSensorUiLabels[6]).disabled().color(colorHex_[6]).size(1).square();
    b.endRow();
  }
  if (b.beginRow()) {
    b.Button_(kColorWidgetIds[1]).label(kSensorUiLabels[1]).disabled().color(colorHex_[1]).size(1).square();
    b.Button_(kColorWidgetIds[0]).label(kSensorUiLabels[0]).disabled().color(colorHex_[0]).size(1).square();
    b.Button_(kColorWidgetIds[7]).label(kSensorUiLabels[7]).disabled().color(colorHex_[7]).size(1).square();
    b.endRow();
  }
  if (b.beginRow()) {
    b.Display_(kDiagWidgetId, diagText_).label("Status").rows(2).size(3);
    b.endRow();
  }
}

void GyverHubDebugUi::syncLocalState() {
  bool hasError = false;
  diagText_[0] = '\0';

  for (uint8_t i = 0; i < sensor_ring::kSensorCount; i++) {
    const sensor_ring::SensorResult& result = sensors_.result(i);
    colorHex_[i] = gh::Color(result.displayedColor.r, result.displayedColor.g, result.displayedColor.b).getHEX();

    if (!result.online || !result.hasData) {
      hasError = true;
      const size_t len = strlen(diagText_);
      if (len < (sizeof(diagText_) - 1)) {
        snprintf(
            diagText_ + len,
            sizeof(diagText_) - len,
            "%sS%u(ch%u):%s",
            len ? "; " : "",
            (unsigned)(i + 1),
            (unsigned)result.channel,
            result.statusText);
      }
    }
  }

  if (!hasError) {
    snprintf(diagText_, sizeof(diagText_), "all sensors ok");
  }
}
