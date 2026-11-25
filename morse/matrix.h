#pragma once
#include <Arduino.h>

// The 5x5 LED matrix and its on-screen copy, the console cursor. Devices
// without a matrix have just the copy.
//
// Coordinates are 1-based as seen in the mounted orientation:
// row 1 is the top, column 1 is the left.
void mxBegin();
void mxClear();
void mxShow();
void mxSet(int row, int col, uint32_t color);
// Same, but the screen mirror shows screenColor instead of color
void mxSet(int row, int col, uint32_t color, uint32_t screenColor);
void mxFillRow(int row, uint32_t color);
void mxFill(uint32_t color);
// Colour from perceived levels; gamma and the brightness cap apply on output
uint32_t mxColor(uint8_t r, uint8_t g, uint8_t b);
// Colour the screen mirror shows for one LED, before gamma
uint32_t mxGet(int row, int col);
// True once after each mxShow()
bool mxTakeChanged();

// Light one LED now and turn it off after ms. One blink at a time; a new
// blink or mxClear() cancels the current one. Needs mxUpdate() every loop.
void mxBlink(int row, int col, uint32_t color, uint32_t ms);
void mxUpdate();
