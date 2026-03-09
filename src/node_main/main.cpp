#include <Adafruit_TCS34725.h>
#include <Arduino.h>
#include <FastLED.h>
#define GH_NO_STREAM
#include <GyverHub.h>
#include <Wire.h>

#include "ColorCalibration.h"
#include "ColorHelpers.h"
#include <GyverHubNet.h>
#include <GyverHubSettings.h>

constexpr uint8_t I2C_SDA_PIN = 21;
constexpr uint8_t I2C_SCL_PIN = 22;
constexpr uint32_t I2C_CLOCK_HZ = 400000;
constexpr uint8_t TCA9548A_ADDRESS = 0x70;
constexpr uint8_t TCA9548A_CHANNEL = 0;  // SD0/SC0
constexpr uint32_t SENSOR_READ_INTERVAL_MS = 30;
constexpr uint32_t LED_UPDATE_INTERVAL_MS = 16;
constexpr uint32_t HUB_UPDATE_INTERVAL_MS = 250;
constexpr uint32_t SERIAL_UPDATE_INTERVAL_MS = 250;
constexpr uint8_t TCS_LED_PIN = 27;
constexpr uint8_t STRIP_PIN = 4; // D4 = GPIO4
constexpr uint16_t STRIP_LED_COUNT = 30;
constexpr uint16_t ACTIVE_LED_COUNT = 20;
constexpr uint8_t STRIP_BRIGHTNESS = 255;
constexpr float LED_SMOOTH_ALPHA = 0.28f;
constexpr uint8_t SENSOR_DEADBAND = 2;

float ltc[3] = {1, 0.95, 0.75}; // коэффициенты коррекции цветовой температуры
CRGB leds[STRIP_LED_COUNT];
GyverHub hub;
uint32_t hubColor = 0;
char hubRGBText[20] = "0,0,0";
char hubRawText[64] = "R:0 G:0 B:0 C:0";
char hubStatusText[80] = "INIT";
CRGB targetColor = CRGB::Black;
CRGB displayedColor = CRGB::Black;
bool hubStarted = false;
color_calib::Processor calibration;

Adafruit_TCS34725 tcs(
    TCS34725_INTEGRATIONTIME_24MS,
    TCS34725_GAIN_16X);

static_assert(ACTIVE_LED_COUNT <= STRIP_LED_COUNT, "ACTIVE_LED_COUNT must be <= STRIP_LED_COUNT");

bool selectTCAChannel(uint8_t channel) {
  if (channel > 7) return false;
  Wire.beginTransmission(TCA9548A_ADDRESS);
  Wire.write(1u << channel);
  return Wire.endTransmission() == 0;
}

void build(gh::Builder& b) {
  b.Title(GH_TITLE_TEXT);
  if (b.beginRow()) {
    b.Color_(GH_WIDGET_COLOR_ID, &hubColor).label(GH_COLOR_LABEL).disabled();
    b.Display_(GH_WIDGET_RGB_ID, hubRGBText).label(GH_RGB_LABEL).rows(1).size(2);
    b.endRow();
  }
  if (b.beginRow()) {
    b.Spinner_(GH_WIDGET_GATE_LOW_ID, &calibration.settings.clearGateLow)
        .label("Gate low")
        .range(0, color_calib::CLEAR_PROCESSING_MAX, 1)
        .size(1);
    b.Spinner_(GH_WIDGET_GATE_HIGH_ID, &calibration.settings.clearGateHigh)
        .label("Gate high")
        .range(1, color_calib::CLEAR_PROCESSING_MAX, 1)
        .size(1);
    b.Spinner_(GH_WIDGET_BRIGHT_REF_ID, &calibration.settings.clearBrightRef)
        .label("Bright ref")
        .range(2, color_calib::CLEAR_PROCESSING_MAX, 1)
        .size(1);
    b.endRow();
  }
  if (b.beginRow()) {
    b.Spinner_(GH_WIDGET_CALIB_SAMPLES_ID, &calibration.settings.darkCalibSamples)
        .label("Calib N")
        .range(color_calib::DARK_CALIB_SAMPLES_MIN, color_calib::DARK_CALIB_SAMPLES_MAX, 1)
        .size(1);
    if (b.Button_(GH_WIDGET_DARK_CALIB_ID).label("Calibrate dark").size(2).click()) {
      calibration.requestDarkCalibration();
    }
    b.endRow();
  }
  if (b.beginRow()) {
    b.Display_(GH_WIDGET_STATUS_ID, hubStatusText).label(GH_STATUS_LABEL).rows(2).size(2);
    b.Display_(GH_WIDGET_RAW_ID, hubRawText).label(GH_RAW_LABEL).rows(2).size(2);
    b.endRow();
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  Wire.setClock(I2C_CLOCK_HZ);

  if (!selectTCAChannel(TCA9548A_CHANNEL)) {
    Serial.println("TCA9548A not found. Check wiring and power.");
    while (true) {
      delay(1000);
    }
  }

  if (!tcs.begin()) {
    Serial.println("TCS34725 not found. Check wiring and power.");
    while (true) {
      delay(1000);
    }
  }

  Serial.println("TCS34725 ready");
  Serial.println("r,g,b,c");
  pinMode(TCS_LED_PIN, OUTPUT);
  digitalWrite(TCS_LED_PIN, LOW);

  FastLED.addLeds<WS2812B, STRIP_PIN, GRB>(leds, STRIP_LED_COUNT);
  FastLED.setBrightness(STRIP_BRIGHTNESS);
  color_helpers::renderStrip(leds, STRIP_LED_COUNT, ACTIVE_LED_COUNT, CRGB::Black);

  if (setupWiFi()) {
    hub.config(GH_NETWORK_PREFIX, GH_DEVICE_NAME, GH_DEVICE_ICON);
    hub.onBuild(build);
    hub.begin();
    hubStarted = true;
  } else {
    Serial.println("Network is not available. Hub disabled.");
  }
  calibration.formatRawText(hubRawText, sizeof(hubRawText));
  calibration.formatStatusText(hubStatusText, sizeof(hubStatusText));
}

void loop() {
  if (hubStarted) {
    hub.tick();
  }

  static uint32_t sensorTimer = 0;
  static uint32_t ledTimer = 0;
  static uint32_t hubTimer = 0;
  static uint32_t serialTimer = 0;
  static float currentR = 0.0f;
  static float currentG = 0.0f;
  static float currentB = 0.0f;

  uint32_t now = millis();
  if (now - sensorTimer >= SENSOR_READ_INTERVAL_MS) {
    sensorTimer = now;

    if (!selectTCAChannel(TCA9548A_CHANNEL)) {
      targetColor = CRGB::Black;
      calibration.formatRawText(hubRawText, sizeof(hubRawText));
      snprintf(hubStatusText, sizeof(hubStatusText), "TCA9548A channel select failed");
      return;
    }

    uint16_t rawR, rawG, rawB, rawC;
    tcs.getRawData(&rawR, &rawG, &rawB, &rawC);
    calibration.processRaw(rawR, rawG, rawB, rawC, ltc, targetColor, SENSOR_DEADBAND);
    calibration.formatRawText(hubRawText, sizeof(hubRawText));
    calibration.formatStatusText(hubStatusText, sizeof(hubStatusText));
  }

  now = millis();
  if (now - ledTimer >= LED_UPDATE_INTERVAL_MS) {
    ledTimer = now;

    CRGB nextColor;
    nextColor.r = color_helpers::smoothStep(currentR, targetColor.r, LED_SMOOTH_ALPHA);
    nextColor.g = color_helpers::smoothStep(currentG, targetColor.g, LED_SMOOTH_ALPHA);
    nextColor.b = color_helpers::smoothStep(currentB, targetColor.b, LED_SMOOTH_ALPHA);

    if (nextColor != displayedColor) {
      displayedColor = nextColor;
      color_helpers::renderStrip(leds, STRIP_LED_COUNT, ACTIVE_LED_COUNT, displayedColor);
    }
  }

  now = millis();
  if (hubStarted && (now - hubTimer >= HUB_UPDATE_INTERVAL_MS)) {
    hubTimer = now;
    hubColor = gh::Color(displayedColor.r, displayedColor.g, displayedColor.b).getHEX();
    snprintf(hubRGBText, sizeof(hubRGBText), "%u,%u,%u", displayedColor.r, displayedColor.g, displayedColor.b);

    static uint32_t sentColor = 0xFFFFFFFFu;
    static char sentRGB[sizeof(hubRGBText)] = "";
    static char sentRaw[sizeof(hubRawText)] = "";
    static char sentStatus[sizeof(hubStatusText)] = "";

    if (hub.canSend()) {
      if (hubColor != sentColor) {
        hub.update(GH_WIDGET_COLOR_ID).value(hubColor);
        sentColor = hubColor;
      }
      if (strcmp(hubRGBText, sentRGB) != 0) {
        hub.update(GH_WIDGET_RGB_ID).value(hubRGBText);
        strncpy(sentRGB, hubRGBText, sizeof(sentRGB) - 1);
        sentRGB[sizeof(sentRGB) - 1] = '\0';
      }
      if (strcmp(hubRawText, sentRaw) != 0) {
        hub.update(GH_WIDGET_RAW_ID).value(hubRawText);
        strncpy(sentRaw, hubRawText, sizeof(sentRaw) - 1);
        sentRaw[sizeof(sentRaw) - 1] = '\0';
      }
      if (strcmp(hubStatusText, sentStatus) != 0) {
        hub.update(GH_WIDGET_STATUS_ID).value(hubStatusText);
        strncpy(sentStatus, hubStatusText, sizeof(sentStatus) - 1);
        sentStatus[sizeof(sentStatus) - 1] = '\0';
      }
    }
  }

  now = millis();
  if (now - serialTimer >= SERIAL_UPDATE_INTERVAL_MS) {
    serialTimer = now;
    Serial.print("RGB:\t");
    Serial.print(displayedColor.r);
    Serial.print(',');
    Serial.print(displayedColor.g);
    Serial.print(',');
    Serial.print(displayedColor.b);
    Serial.print("\tCraw:\t");
    Serial.print(calibration.latestRawC());
    Serial.print("\tCcorr:\t");
    Serial.print(calibration.latestCorrectedC());
    Serial.print("\tmode:\t");
    Serial.print(calibration.darkGateActive() ? "dark" : "live");
    Serial.print("\n");
  }
}
