#pragma once

#include <Arduino.h>
#include <FastLED.h>

namespace color_helpers {

// Maps a contiguous range of LEDs to a specific sensor index.
struct LedZone {
  uint16_t first;   // first LED index (inclusive)
  uint16_t last;    // last LED index (inclusive)
  uint8_t sensor;   // sensor index 0-7
};

uint8_t applyDeadband(uint8_t previous, uint8_t value, uint8_t deadband);
float clamp01(float value);
uint8_t smoothStep(float& current, uint8_t target, float alpha);
void renderStrip(CRGB* leds, uint16_t stripLedCount, uint16_t activeLedCount, const CRGB& color);

// Fills each LED zone with the color of its assigned sensor, then calls FastLED.show().
// colors[] must have at least as many entries as the max sensor index in zones[].
void renderStripZoned(
    CRGB* leds,
    uint16_t count,
    const LedZone* zones,
    uint8_t numZones,
    const CRGB* colors);

// Apply hue rotation and saturation scaling to a raw sensor color.
// hueShift: -127..+127 (additive hue rotation in FastLED units, 0 = no change)
// saturation: 0..255 (0 = greyscale, 255 = full color, applied as a multiplier)
CRGB calibrateColor(CRGB color, int hueShift, int saturation);

} // namespace color_helpers

