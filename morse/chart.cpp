#include "chart.h"
#include "display.h"
#include "morse_code.h"

static const int COLS = 4, ROWS = 7;  // column-major: A-G, H-N, O-U, V-Z
static const int COL_W = 160 / COLS;
static const int CODE_X = 9;    // code starts this far right of the letter
static const int SYMBOL_W = 7;  // monospace cell for a dot or a dash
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

    // Dash fills the cell less a 2px gap; dot is centred under it
    int sx = x + CODE_X;
    for (const char *s = code; *s; s++, sx += SYMBOL_W) {
      if (*s == '.') canvas.fillRect(sx + 2, y + 3, 2, 2, match ? green : grey);
      else canvas.fillRect(sx, y + 3, 5, 2, match ? red : grey);
    }
  }
}
