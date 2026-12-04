#include "ui/chart.h"
#include "drivers/display.h"
#include "code/morse_code.h"

// Column-major; the layout sizes are in device.h
static const int ROWS = (26 + CHART_COLS - 1) / CHART_COLS;
static const int COL_W = DISPLAY_W / CHART_COLS;
static const int DOT_DX = (CHART_DASH_W - CHART_DOT_W + 1) / 2;
static const int MAX_ROW_H = 9;

void chartDraw(int y0, int h, const char *prefix) {
  int rowH = min(MAX_ROW_H, h / ROWS);
  y0 += (h - rowH * ROWS) / 2;
  size_t prefixLen = strlen(prefix);

  const uint16_t white = col(255, 255, 255);
  const uint16_t green = col(0, 220, 0);
  const uint16_t red = col(240, 40, 40);
  const uint16_t grey = col(55, 55, 55);

  canvas.setTextSize(1);
  for (int i = 0; i < 26; i++) {
    char c = 'A' + i;
    const char *code = morseEncode(c);
    bool match = strncmp(code, prefix, prefixLen) == 0;
    int x = (i / ROWS) * COL_W;
    int y = y0 + (i % ROWS) * rowH;

    canvas.setTextColor(match ? white : grey);
    canvas.setCursor(x + 1, y);
    canvas.print(c);

    // A dot is centred in the width of a dash
    int sx = x + CHART_CODE_X;
    for (const char *s = code; *s; s++, sx += CHART_SYMBOL_W) {
      if (*s == '.') canvas.fillRect(sx + DOT_DX, y + 3, CHART_DOT_W, 2, match ? green : grey);
      else canvas.fillRect(sx, y + 3, CHART_DASH_W, 2, match ? red : grey);
    }
  }
}
