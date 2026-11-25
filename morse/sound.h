#pragma once
#include <Arduino.h>

// Key beep. Does nothing on devices without a buzzer.
void soundBegin();
// volume is 0..1
void soundOn(float volume);
void soundOff();
