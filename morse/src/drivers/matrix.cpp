#include "drivers/matrix.h"
#include "device.h"
#include "config/constants.h"

// Without a matrix (HAS_MATRIX 0) only the screen mirror is kept

// What the screen mirror shows for each LED: its colour as set, before gamma
// and the brightness cap, unless mxSet was given a separate screen colour
static uint32_t shown[5][5];
static bool changed;

#if HAS_MATRIX
#include <Adafruit_NeoPixel.h>

static Adafruit_NeoPixel strip(25, MATRIX_PIN, NEO_GRB + NEO_KHZ800);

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

#endif

void mxBegin() {
#if HAS_MATRIX
  strip.begin();
  strip.show();
#endif
}

static int blinkRow = 0, blinkCol;  // blinkRow 0 = no blink running
static uint32_t blinkEnd;

void mxClear() {
#if HAS_MATRIX
  strip.clear();
#endif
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
#if HAS_MATRIX
  strip.show();
#endif
  changed = true;
}

void mxSet(int row, int col, uint32_t color) { mxSet(row, col, color, color); }

void mxSet(int row, int col, uint32_t color, uint32_t screenColor) {
  if (row < 1 || row > 5 || col < 1 || col > 5) return;
  shown[row - 1][col - 1] = screenColor;
#if HAS_MATRIX
  strip.setPixelColor(matrixIndex(row, col), ledColor(color));
#endif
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

uint32_t mxColor(uint8_t r, uint8_t g, uint8_t b) { return (uint32_t)r << 16 | (uint32_t)g << 8 | b; }
