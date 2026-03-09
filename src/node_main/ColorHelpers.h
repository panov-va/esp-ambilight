#pragma once

#include <Arduino.h>
#include <FastLED.h>

namespace color_helpers {

uint8_t applyDeadband(uint8_t previous, uint8_t value, uint8_t deadband);
float clamp01(float value);
uint8_t smoothStep(float& current, uint8_t target, float alpha);
void renderStrip(CRGB* leds, uint16_t stripLedCount, uint16_t activeLedCount, const CRGB& color);

} // namespace color_helpers

