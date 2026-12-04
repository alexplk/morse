#pragma once
#include <Arduino.h>
#include "drivers/key_pins.h"

// Debounced keys, from the pins in KEYS in device.h. A key with several pins
// is down while any of them is.

void keysBegin();
// Call once per loop before the queries below
void keysUpdate();
bool keyDown(Key k);
bool keyPressed(Key k);   // went down this update
bool keyReleased(Key k);  // came up this update
// How long the last press lasted, valid when keyReleased() is true
uint32_t keyPressMs(Key k);
// How long the current press has lasted so far, 0 when up
uint32_t keyHeldMs(Key k);
// Beep loudness of the loudest of a key's pins held right now
float keyVolume(Key k);
