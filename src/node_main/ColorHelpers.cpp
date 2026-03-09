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

} // namespace color_helpers

