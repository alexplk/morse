#include "terminal.h"
#include "constants.h"
#include "display.h"
#include "settings.h"
#include "chart.h"
#include "matrix.h"

static const int SCREEN_W = DISPLAY_W, SCREEN_H = DISPLAY_H;
static const int CHAR_W = 6 * TERM_TEXT_SIZE, CHAR_H = 8 * TERM_TEXT_SIZE;
static const int FOOTER_H = 8 * FOOTER_TEXT_SIZE + 2;
static const int FOOTER_CHAR_W = 6 * FOOTER_TEXT_SIZE;
static const int COLS = SCREEN_W / CHAR_W;
static const int MAX_ROWS = SCREEN_H / CHAR_H;

// Cursor mirrors the 5x5 matrix: blocks as big as fit five to a line,
// centred vertically in the line (rounding the gap above up). It starts at
// its cell's left edge and may overlap the next cell, which is always empty.
static const int CURSOR_BLOCK = CHAR_H / 5;
static const int CURSOR_SIZE = 5 * CURSOR_BLOCK;
static const int CURSOR_DY = (CHAR_H - CURSOR_SIZE + 1) / 2;

struct Cell {
  char c;
  bool bad;
};

static Cell cells[MAX_ROWS][COLS];
static int rows = MAX_ROWS;  // console rows in the current layout
static int curRow = 0, curCol = 0;
static char footer[48] = "";
static bool footerLeft = false;
static char prefix[16] = "";
static bool dirty = true;

// The chart takes all the space below the console, so it hides the footer
static bool footerShown() { return settings.extras != EXTRAS_OFF && !settings.chart; }

static void clearRow(int r) {
  for (int c = 0; c < COLS; c++) cells[r][c] = {' ', false};
}

static void scrollUp(int n) {
  memmove(cells[0], cells[n], sizeof(cells[0]) * (MAX_ROWS - n));
  for (int r = MAX_ROWS - n; r < MAX_ROWS; r++) clearRow(r);
  curRow -= n;
}

// One-line console: slide the line left a character, ticker style
static void shiftLeft() {
  memmove(&cells[curRow][0], &cells[curRow][1], sizeof(Cell) * (COLS - 1));
  cells[curRow][COLS - 1] = {' ', false};
  curCol = COLS - 1;
}

static void lineFeed() {
  curCol = 0;
  if (curRow == rows - 1) scrollUp(1);
  curRow++;
}

// Console rows follow the Extras and Chart settings. Shrinking keeps the
// most recent lines.
static void applyLayout() {
  int want;
  if (settings.chart) want = 1;
  else want = (SCREEN_H - (footerShown() ? FOOTER_H : 0)) / CHAR_H;
  if (want == rows) return;
  if (curRow >= want) scrollUp(curRow - want + 1);
  rows = want;
}

void termBegin() {
  for (int r = 0; r < MAX_ROWS; r++) clearRow(r);
  curRow = curCol = 0;
  dirty = true;
}

// Makes room as soon as a line fills, so there's always a cell for the
// cursor: a new line, or in the one-line console a shift left
void termPut(char c, bool bad) {
  applyLayout();
  cells[curRow][curCol++] = {c, bad};
  if (curCol == COLS) {
    if (rows == 1) shiftLeft();
    else lineFeed();
  }
  dirty = true;
}

void termSpace() {
  if (curCol == 0) return;
  if (cells[curRow][curCol - 1].c == ' ') return;  // spaces don't stack
  termPut(' ');
}

void termNewline() {
  applyLayout();
  // A one-line console keeps flowing; a line break there is just a space
  if (rows == 1) {
    termSpace();
  } else if (curCol > 0) {
    lineFeed();
    dirty = true;
  }
}

void termFooter(const char *text, bool leftAlign) {
  if (strcmp(footer, text) == 0 && footerLeft == leftAlign) return;
  strlcpy(footer, text, sizeof(footer));
  footerLeft = leftAlign;
  if (footerShown()) dirty = true;
}

void termChartPrefix(const char *pattern) {
  if (strcmp(prefix, pattern) == 0) return;
  strlcpy(prefix, pattern, sizeof(prefix));
  if (settings.chart) dirty = true;
}

void termRedraw() { dirty = true; }

static void drawCursor(int x, int y) {
  canvas.fillRect(x, y, CURSOR_SIZE, CURSOR_SIZE, 0);
  for (int r = 0; r < 5; r++) {
    for (int c = 0; c < 5; c++) {
      uint32_t p = mxGet(r + 1, c + 1);
      if (!p) continue;
      int bx = x + c * CURSOR_BLOCK, by = y + r * CURSOR_BLOCK;
#if DISPLAY_MONO
      // No shades: a block's size shows its brightness, and any lit block is
      // at least 2px so dim blinks stay visible
      int level = min(255, (int)(p >> 16 & 255) + (int)(p >> 8 & 255) + (int)(p & 255));
      int size = max(2, (level * CURSOR_BLOCK + 127) / 255);
      canvas.fillRect(bx, by, size, size, col(255, 255, 255));
#else
      canvas.fillRect(bx, by, CURSOR_BLOCK, CURSOR_BLOCK, col(p >> 16, p >> 8, p));
#endif
    }
  }
}

// Full redraw when content changed; otherwise just the cursor when the
// matrix changed, which is fast enough to follow every animation step
void termRefresh() {
  bool matrixChanged = mxTakeChanged();
  int cx = curCol * CHAR_W, cy = curRow * CHAR_H + CURSOR_DY;
  if (!dirty) {
    if (matrixChanged) {
      drawCursor(cx, cy);
      displayPushRect(cx, cy, CURSOR_SIZE, CURSOR_SIZE);
    }
    return;
  }
  dirty = false;
  applyLayout();
  cx = curCol * CHAR_W;
  cy = curRow * CHAR_H + CURSOR_DY;

  canvas.fillScreen(0);
  const uint16_t white = col(255, 255, 255);
#if !DISPLAY_MONO
  const uint16_t red = col(255, 60, 60);
#endif
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < COLS; c++) {
      const Cell &cell = cells[r][c];
      if (cell.c == ' ') continue;
#if DISPLAY_MONO
      // Bad characters are inverted, as there's no red
      uint16_t fg = cell.bad ? 0 : white, bg = cell.bad ? white : 0;
#else
      uint16_t fg = cell.bad ? red : white, bg = 0;
#endif
      canvas.drawChar(c * CHAR_W, r * CHAR_H, cell.c, fg, bg, TERM_TEXT_SIZE);
    }
  }
  drawCursor(cx, cy);

  if (settings.chart) {
    int y = rows * CHAR_H;
    chartDraw(y, SCREEN_H - y, prefix);
  }

  if (footerShown()) {
    // Too wide: keep the end in view and let the start run off the left edge
    int w = (int)strlen(footer) * FOOTER_CHAR_W - FOOTER_TEXT_SIZE;  // without the last gap
    int x = footerLeft && w <= SCREEN_W - 2 ? 1 : SCREEN_W - 2 - w;
    int y = SCREEN_H - 8 * FOOTER_TEXT_SIZE - 1;
    const uint16_t grey = col(140, 140, 140);
    for (const char *p = footer; *p; p++, x += FOOTER_CHAR_W) {
      canvas.drawChar(x, y, *p, grey, grey, FOOTER_TEXT_SIZE);
    }
  }

  displayPush();
}
