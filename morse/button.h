#pragma once
#include <Arduino.h>

void buttonBegin();
// Call once per loop before the queries below
void buttonUpdate();
bool buttonDown();
bool buttonPressed();   // went down this update
bool buttonReleased();  // came up this update
// How long the last press lasted, valid when buttonReleased() is true
uint32_t buttonPressMs();
// How long the current press has lasted so far, 0 when up
uint32_t buttonHeldMs();

// Which physical key is held right now (not debounced)
bool buttonMainHeld();
bool buttonOnboardHeld();

// Key LED, perceived brightness 0..1. Does nothing on devices without one.
void buttonLed(float level);
