#include "StripSettings.h"

#include <Preferences.h>

namespace strip_settings {

static constexpr const char* kNs = "ambi";

void load(StripSettings& s) {
  Preferences prefs;
  if (!prefs.begin(kNs, /*readOnly=*/true)) return;
  s.brightness = prefs.getInt("bright", s.brightness);
  s.hueShift   = prefs.getInt("hue",    s.hueShift);
  s.saturation = prefs.getInt("sat",    s.saturation);
  s.stripOn    = prefs.getBool("on",    s.stripOn);
  prefs.end();
}

void save(const StripSettings& s) {
  Preferences prefs;
  if (!prefs.begin(kNs, /*readOnly=*/false)) return;
  prefs.putInt("bright", s.brightness);
  prefs.putInt("hue",    s.hueShift);
  prefs.putInt("sat",    s.saturation);
  prefs.putBool("on",    s.stripOn);
  prefs.end();
}

void resetCalib(StripSettings& s) {
  s.brightness = 200;
  s.hueShift   = 0;
  s.saturation = 255;
  save(s);
}

}  // namespace strip_settings
