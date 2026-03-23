#pragma once

// Wi-Fi credentials for STA mode.
#define GH_WIFI_SSID "Keenetic-8836"
#define GH_WIFI_PASS "7373100982"

// Fallback AP mode credentials.
#define GH_AP_SSID "ESP32-ColorHub"
#define GH_AP_PASS "12345678"

// Hub identification.
#define GH_NETWORK_PREFIX "MyDevices"
#define GH_DEVICE_NAME "TCS34725 x8"
#define GH_DEVICE_ICON "f53f"

// UI widget IDs and labels.
#define GH_WIDGET_STRIP_TEST_MODE_ID "strip_test_mode"
#define GH_WIDGET_STRIP_ON_ID "strip_on"
#define GH_WIDGET_BRIGHTNESS_ID "brightness"
#define GH_WIDGET_HUE_SHIFT_ID "hue_shift"
#define GH_WIDGET_SATURATION_ID "saturation"
#define GH_WIDGET_RESET_CALIB_ID "reset_calib"
#define GH_WIDGET_COLOR_ID "sensor_color"
#define GH_WIDGET_RGB_ID "sensor_rgb"
#define GH_WIDGET_RAW_ID "sensor_raw"
#define GH_WIDGET_STATUS_ID "sensor_status"
#define GH_WIDGET_DARK_CALIB_ID "dark_calib"
#define GH_WIDGET_GATE_LOW_ID "gate_low"
#define GH_WIDGET_GATE_HIGH_ID "gate_high"
#define GH_WIDGET_BRIGHT_REF_ID "bright_ref"
#define GH_WIDGET_CALIB_SAMPLES_ID "calib_samples"
#define GH_TITLE_TEXT "TCS34725 x8 Debug"
#define GH_COLOR_LABEL "Color"
#define GH_RGB_LABEL "RGB"
#define GH_RAW_LABEL "Raw RGBC"
#define GH_STATUS_LABEL "State"

// Connection tuning.
constexpr uint32_t GH_WIFI_CONNECT_TIMEOUT_MS = 15000;
