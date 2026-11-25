#pragma once
#include <Adafruit_ST7735.h>

// Draw into `canvas`, then call displayPush() to send it to the screen
extern GFXcanvas16 canvas;

void displayBegin();
void displayPush();
// Send just one rectangle of the canvas, for small fast updates
void displayPushRect(int x, int y, int w, int h);
// The panel is BGR, so use this instead of color565
uint16_t col(uint8_t r, uint8_t g, uint8_t b);
