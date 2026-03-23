#include "Tca9548a.h"

Tca9548a::Tca9548a(TwoWire& wire, uint8_t address)
    : wire_(wire), address_(address) {}

bool Tca9548a::begin() {
  selectedChannel_ = -1;
  return writeMask(0x00);
}

bool Tca9548a::selectChannel(uint8_t channel) {
  if (channel > 7) return false;
  if (selectedChannel_ == (int8_t)channel) return true;

  if (!writeMask((uint8_t)(1u << channel))) {
    selectedChannel_ = -1;
    return false;
  }

  selectedChannel_ = (int8_t)channel;
  return true;
}

uint8_t Tca9548a::address() const {
  return address_;
}

int8_t Tca9548a::selectedChannel() const {
  return selectedChannel_;
}

TwoWire& Tca9548a::wire() {
  return wire_;
}

bool Tca9548a::writeMask(uint8_t mask) {
  wire_.beginTransmission(address_);
  wire_.write(mask);
  return wire_.endTransmission() == 0;
}
