#pragma once
#include <Arduino.h>

// The signal LEDs: the key's own LED and the board's, lit together. Does
// nothing on devices without either.
void ledBegin();
// Perceived brightness 0..1, 0 = off
void ledSet(float level);
