#pragma once
#include <stdint.h>

// Keys as the UI sees them. Each device lists its physical keys in KEYS in
// device.h and says which of these each one is.
enum Key : uint8_t {
  KEY_PRIMARY,    // keys Morse
  KEY_SECONDARY,  // a second key, for devices that have one
  KEY_COUNT
};

struct KeyPin {
  uint8_t pin;   // LOW when pressed
  Key key;
  float volume;  // beep loudness when keying with it, 0..1 times the Volume setting
};
