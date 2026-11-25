#pragma once
#include <Arduino.h>
#include "constants.h"

void soundBegin();
// volume is 0..1
void soundOn(float volume, uint32_t hz = TONE_HZ);
void soundOff();
