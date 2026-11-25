#pragma once
#include <Adafruit_GFX.h>
#include "device.h"

// Draw into `canvas`, then call displayPush() to send it to the screen.
// Each kind of screen has its own display_*.cpp, picked by device.h.
extern Adafruit_GFX &canvas;

void displayBegin();
void displayPush();
// Send just one rectangle of the canvas, for small fast updates
void displayPushRect(int x, int y, int w, int h);
// Colour for the screen; use this instead of color565. On a one-colour screen
// anything under half brightness is off.
uint16_t col(uint8_t r, uint8_t g, uint8_t b);
