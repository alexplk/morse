#include "matrix.h"
#include "pins.h"
#include "constants.h"
#include <Adafruit_NeoPixel.h>

static Adafruit_NeoPixel strip(25, MATRIX_PIN, NEO_GRB + NEO_KHZ800);

// What the screen mirror shows for each LED: its colour as set, before gamma
// and the brightness cap, unless mxSet was given a separate screen colour
static uint32_t shown[5][5];
static bool changed;

// Every row runs the same direction (no zigzag). With the module upside down
// the strip starts at R5C5 and runs right to left, bottom row first.
static int index(int row, int col) {
  return (5 - row) * 5 + (5 - col);
}

// Gamma and the 100% cap in one step, so low levels are only rounded once.
// Any non-zero level stays at least 1 so it never rounds to off.
static uint8_t level(uint8_t v) {
  if (v == 0) return 0;
  float out = powf(v / 255.0f, MATRIX_GAMMA) * MATRIX_MAX_BRIGHTNESS;
  return max(1L, lroundf(out));
}

static uint32_t ledColor(uint32_t color) {
  return Adafruit_NeoPixel::Color(level(color >> 16), level(color >> 8), level(color));
}

void mxBegin() {
  strip.begin();
  strip.show();
}

static int blinkRow = 0, blinkCol;  // blinkRow 0 = no blink running
static uint32_t blinkEnd;

void mxClear() {
  strip.clear();
  memset(shown, 0, sizeof(shown));
  blinkRow = 0;
}

void mxBlink(int row, int col, uint32_t color, uint32_t ms) {
  if (blinkRow) mxSet(blinkRow, blinkCol, 0);
  mxSet(row, col, color);
  mxShow();
  blinkRow = row;
  blinkCol = col;
  blinkEnd = millis() + ms;
}

void mxUpdate() {
  if (blinkRow && (int32_t)(millis() - blinkEnd) >= 0) {
    mxSet(blinkRow, blinkCol, 0);
    mxShow();
    blinkRow = 0;
  }
}
void mxShow() {
  strip.show();
  changed = true;
}

void mxSet(int row, int col, uint32_t color) { mxSet(row, col, color, color); }

void mxSet(int row, int col, uint32_t color, uint32_t screenColor) {
  if (row < 1 || row > 5 || col < 1 || col > 5) return;
  shown[row - 1][col - 1] = screenColor;
  strip.setPixelColor(index(row, col), ledColor(color));
}

uint32_t mxGet(int row, int col) { return shown[row - 1][col - 1]; }

bool mxTakeChanged() {
  bool c = changed;
  changed = false;
  return c;
}

void mxFillRow(int row, uint32_t color) {
  for (int c = 1; c <= 5; c++) mxSet(row, c, color);
}

void mxFill(uint32_t color) {
  for (int r = 1; r <= 5; r++) mxFillRow(r, color);
}

uint32_t mxColor(uint8_t r, uint8_t g, uint8_t b) { return Adafruit_NeoPixel::Color(r, g, b); }
