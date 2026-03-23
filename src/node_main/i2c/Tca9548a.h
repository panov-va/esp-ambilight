#pragma once

#include <Arduino.h>
#include <Wire.h>

// Thin helper for selecting active channel on TCA9548A.
class Tca9548a {
 public:
  explicit Tca9548a(TwoWire& wire, uint8_t address = 0x70);

  bool begin();
  bool selectChannel(uint8_t channel);

  uint8_t address() const;
  int8_t selectedChannel() const;
  TwoWire& wire();

 private:
  bool writeMask(uint8_t mask);

  TwoWire& wire_;
  uint8_t address_;
  int8_t selectedChannel_ = -1;
};
