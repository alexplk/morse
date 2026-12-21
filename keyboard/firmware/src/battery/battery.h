// How full the battery is, from its voltage. The chip is powered from it directly
// (VDDH) and can measure that itself; no pin or resistors needed.

#pragma once
#include <stdint.h>

namespace battery {

struct Reading {
  uint16_t millivolts;
  bool usb;  // USB power is there
};

Reading read();
// 0 to 100, for a lithium battery (4.2 V full) that is resting or lightly used.
uint8_t percent(uint16_t millivolts);
// With USB in, the chip may be running on that instead: over any battery voltage.
inline bool readable(const Reading &r) { return r.millivolts <= 4300; }

}  // namespace battery
