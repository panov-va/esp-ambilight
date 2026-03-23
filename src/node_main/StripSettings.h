#pragma once
#include <Arduino.h>

// Persistable strip settings: calibration + on/off state.
// Stored in NVS via Preferences ("ambi" namespace).
struct StripSettings {
  int  brightness = 200;  // FastLED global brightness  (10..255)
  int  hueShift   = 0;    // hue rotation applied to all sensor colors (-127..+127)
  int  saturation = 255;  // color saturation multiplier (0=grey, 255=full)
  bool stripOn    = true; // strip on/off
};

namespace strip_settings {

// Load from NVS. If no saved data, keeps struct defaults.
void load(StripSettings& s);

// Save all fields to NVS.
void save(const StripSettings& s);

// Reset only calibration fields (brightness, hueShift, saturation) to defaults and save.
void resetCalib(StripSettings& s);

}  // namespace strip_settings
