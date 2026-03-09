#include "CalibState.h"

#include <Preferences.h>
#include <math.h>

namespace calib {
namespace {

constexpr char kNamespace[] = "calib";

constexpr char kTLX[] = "tlx";
constexpr char kTLY[] = "tly";
constexpr char kTRX[] = "trx";
constexpr char kTRY[] = "try";
constexpr char kBRX[] = "brx";
constexpr char kBRY[] = "bry";
constexpr char kBLX[] = "blx";
constexpr char kBLY[] = "bly";

float clamp01(float value) {
  if (value < 0.0f) return 0.0f;
  if (value > 1.0f) return 1.0f;
  return value;
}

void sanitizeCorner(Corner& corner) {
  corner.x = isfinite(corner.x) ? clamp01(corner.x) : 0.0f;
  corner.y = isfinite(corner.y) ? clamp01(corner.y) : 0.0f;
}

void writeCorner(Preferences& prefs, const char* keyX, const char* keyY, const Corner& corner) {
  prefs.putFloat(keyX, corner.x);
  prefs.putFloat(keyY, corner.y);
}

void readCorner(Preferences& prefs, const char* keyX, const char* keyY, Corner& corner) {
  corner.x = prefs.getFloat(keyX, corner.x);
  corner.y = prefs.getFloat(keyY, corner.y);
}

bool hasAllKeys(Preferences& prefs) {
  return prefs.isKey(kTLX) && prefs.isKey(kTLY) &&
         prefs.isKey(kTRX) && prefs.isKey(kTRY) &&
         prefs.isKey(kBRX) && prefs.isKey(kBRY) &&
         prefs.isKey(kBLX) && prefs.isKey(kBLY);
}

}  // namespace

CalibState CalibStore::defaults() {
  return CalibState{};
}

void CalibStore::sanitize(CalibState& state) {
  sanitizeCorner(state.tl);
  sanitizeCorner(state.tr);
  sanitizeCorner(state.br);
  sanitizeCorner(state.bl);
}

bool CalibStore::isFinite(const CalibState& state) {
  return isfinite(state.tl.x) && isfinite(state.tl.y) &&
         isfinite(state.tr.x) && isfinite(state.tr.y) &&
         isfinite(state.br.x) && isfinite(state.br.y) &&
         isfinite(state.bl.x) && isfinite(state.bl.y);
}

bool CalibStore::begin() {
  state_ = defaults();
  Preferences prefs;

  if (!prefs.begin(kNamespace, true)) {
    hasSavedState_ = false;
    return false;
  }

  if (hasAllKeys(prefs)) {
    readCorner(prefs, kTLX, kTLY, state_.tl);
    readCorner(prefs, kTRX, kTRY, state_.tr);
    readCorner(prefs, kBRX, kBRY, state_.br);
    readCorner(prefs, kBLX, kBLY, state_.bl);
    hasSavedState_ = true;
  } else {
    hasSavedState_ = false;
  }
  prefs.end();

  sanitize(state_);

  if (!hasSavedState_) {
    save();
  }
  return true;
}

const CalibState& CalibStore::state() const {
  return state_;
}

bool CalibStore::update(const CalibState& nextState) {
  if (!isFinite(nextState)) return false;
  state_ = nextState;
  sanitize(state_);
  return true;
}

bool CalibStore::save() {
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;

  writeCorner(prefs, kTLX, kTLY, state_.tl);
  writeCorner(prefs, kTRX, kTRY, state_.tr);
  writeCorner(prefs, kBRX, kBRY, state_.br);
  writeCorner(prefs, kBLX, kBLY, state_.bl);
  prefs.end();

  hasSavedState_ = true;
  return true;
}

bool CalibStore::resetToDefaults() {
  state_ = defaults();
  sanitize(state_);
  return save();
}

}  // namespace calib

