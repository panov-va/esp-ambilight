# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

ESP32-based Ambilight system with 8 multiplexed TCS34725 RGB color sensors and WS2812B LED strip control. Dual-firmware project: **node_main** (color sensor hub) and **node_cam** (ESP32-CAM streaming).

## Build System

PlatformIO (Arduino framework). Default environment is `esp32_main`.

```bash
pio run -e esp32_main          # Build color sensor firmware
pio run -e esp32_cam           # Build camera firmware
pio run -t upload -e esp32_main
pio run -t upload -e esp32_cam
pio device monitor --port /dev/cu.usbserial-110 --baud 115200
```

Hardware ports: `esp32_main` → `/dev/cu.usbserial-110`, `esp32_cam` → `/dev/cu.usbserial-2120`.

## Architecture

### node_main (Color Sensor Hub)

Layered design: **I2C hardware → SensorRing → ColorCalibration → UI**

- **`i2c/Tca9548a`**: Controls TCA9548A 8-channel I2C multiplexer at address 0x70. Caches active channel to avoid redundant bus writes.
- **`sensors/SensorRing`**: Manages 8 TCS34725 sensors via round-robin reads (20ms interval). Handles exponential smoothing (alpha=0.28), deadband filtering, dark calibration offsets, LTC color correction (R×1.0, G×0.95, B×0.75), and automatic sensor retry.
- **`ColorCalibration`**: Dark offset subtraction, hysteresis gating (clearGateLow=8, clearGateHigh=20), normalization to 255. Collects N samples (default 24) for dark calibration.
- **`ColorHelpers`**: Utilities for `renderStrip()` (WS2812B via FastLED), smoothing, deadband.
- **`ui/GyverHubDebug`**: GyverHub web UI with per-sensor color tiles, RGB/RGBC readouts, calibration controls.
- **`main.cpp`**: Timer-based loops — sensor read (20ms), smoothing (16ms), LED update (16ms), UI (100ms), serial debug (1000ms). Hardware: SDA=21, SCL=22, 400kHz I2C; LED strip on pin 4 with 30 LEDs (20 active).

**Sensor physical layout** (numbered 1–8 around TV):
```
4 TL | 5 T  | 6 TR
3 L  | [TV] | 7 R
2 BL | 1 B  | 8 BR
```

Channel mapping (sensor index → TCA9548A channel) is configured via `SensorRing::setChannelMapping()`.

### node_cam (Camera Node)

ESP32-CAM streaming firmware with HTTP server on port 81 (`/jpg` endpoint). Uses PSRAM when available (VGA 640×480) or falls back to QVGA (320×240). Provides calibration routes via `calib/CalibRoutes`. Camera image appears in GyverHub UI via dynamic URLs with timestamps to prevent caching.

## Key Configuration

**`include/GyverHubSettings.h`**: WiFi credentials (STA + AP fallback), GyverHub device name ("TCS34725 x8"), prefix ("MyDevices"), connection timeout (15s). This file contains hardcoded WiFi credentials — do not expose publicly.

**`platformio.ini`**: Library dependencies — Adafruit TCS34725, Adafruit BusIO, FastLED, GyverHub.
