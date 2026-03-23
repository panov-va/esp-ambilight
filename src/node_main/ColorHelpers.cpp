#include "ColorHelpers.h"

#include <math.h>

namespace color_helpers {

uint8_t applyDeadband(uint8_t previous, uint8_t value, uint8_t deadband) {
  return (abs((int)value - (int)previous) <= deadband) ? previous : value;
}

float clamp01(float value) {
  if (value < 0.0f) return 0.0f;
  if (value > 1.0f) return 1.0f;
  return value;
}

uint8_t smoothStep(float& current, uint8_t target, float alpha) {
  current += ((float)target - current) * alpha;
  if (fabsf(current - target) < 0.5f) current = target;
  return constrain((int)lroundf(current), 0, 255);
}

void renderStrip(CRGB* leds, uint16_t stripLedCount, uint16_t activeLedCount, const CRGB& color) {
  if (!leds || stripLedCount == 0) return;

  if (activeLedCount > stripLedCount) activeLedCount = stripLedCount;
  fill_solid(leds, activeLedCount, color);
  if (activeLedCount < stripLedCount) {
    fill_solid(leds + activeLedCount, stripLedCount - activeLedCount, CRGB::Black);
  }
  FastLED.show();
}

void renderStripZoned(
    CRGB* leds,
    uint16_t count,
    const LedZone* zones,
    uint8_t numZones,
    const CRGB* colors) {
  if (!leds || count == 0 || !zones || numZones == 0 || !colors) return;

  fill_solid(leds, count, CRGB::Black);
  for (uint8_t z = 0; z < numZones; z++) {
    const uint16_t first = zones[z].first;
    const uint16_t last  = zones[z].last;
    if (first >= count || last >= count || last < first) continue;
    fill_solid(leds + first, last - first + 1, colors[zones[z].sensor]);
  }
  FastLED.show();
}

CRGB calibrateColor(CRGB color, int hueShift, int saturation) {
  CHSV hsv = rgb2hsv_approximate(color);
  hsv.hue = (uint8_t)((int16_t)hsv.hue + hueShift);
  hsv.sat = (uint8_t)constrain((int32_t)hsv.sat * saturation / 255, 0, 255);
  CRGB result;
  hsv2rgb_rainbow(hsv, result);
  return result;
}

} // namespace color_helpers

