#include "terminal.h"
#include "constants.h"
#include "display.h"
#include "settings.h"
#include "chart.h"
#include "matrix.h"
#include "protocol.h"
#include "link.h"

static const int SCREEN_W = DISPLAY_W, SCREEN_H = DISPLAY_H;
static const int CHAR_W = 6 * TERM_TEXT_SIZE, CHAR_H = 8 * TERM_TEXT_SIZE;
static const int FOOTER_H = 8 * FOOTER_TEXT_SIZE + 2;
static const int FOOTER_CHAR_W = 6 * FOOTER_TEXT_SIZE;
static const int COLS = SCREEN_W / CHAR_W;

// A user's letter, in the small font, in a box at the left of one cell, centred
// on the height of the text beside it
static const int TAG_PAD = 2;
static const int TAG_W = 5 + 2 * TAG_PAD, TAG_H = 7 + 2 * TAG_PAD;
static const int TAG_DY = (7 * TERM_TEXT_SIZE - TAG_H + 1) / 2;

// Cursor mirrors the 5x5 matrix: blocks as big as fit five to a line,
// centred vertically in the line (rounding the gap above up). It starts at
// its cell's left edge and may overlap the next cell, which is always empty.
static const int CURSOR_BLOCK = CHAR_H / 5;
static const int CURSOR_SIZE = 5 * CURSOR_BLOCK;
static const int CURSOR_DY = (CHAR_H - CURSOR_SIZE + 1) / 2;

// One user's line. This device's open line is always the last.
struct Line {
  uint8_t user;
  bool open;
  bool keyOn;        // another user's key is down
  uint8_t len;
  uint32_t touched;  // last character or signal
  char text[96];
};
static const int LINE_CAP = sizeof(Line::text);
static const int LINE_DROP = 24;  // cut from the start of a full line
static const int MAX_LINES = 24;
static Line lines[MAX_LINES];
static int lineCount = 0;

// Everyone's characters in order of arrival, for the ticker
struct TickerChar {
  uint8_t user;
  char c;
};
static const int TICKER_LEN = 40;  // more than fit on a line
static TickerChar ticker[TICKER_LEN];
static int tickerCount = 0;

static char footer[48] = "";
static bool footerLeft = false;
static char prefix[16] = "";
static bool dirty = true;
static int cursorX = 0, cursorY = 0;

// The chart takes all the space below the console, so it hides the footer
static bool footerShown() { return settings.extras != EXTRAS_OFF && !settings.chart; }

static int me() { return settings.userId; }

uint16_t userColor(int user) {
  const Rgb &c = USER_COLORS[(max(user, 1) - 1) % USER_COUNT];
  return col(c.r, c.g, c.b);
}

void termBegin() {
  lineCount = tickerCount = 0;
  dirty = true;
}

static void removeLine(int i) {
  memmove(lines + i, lines + i + 1, sizeof(Line) * (lineCount - i - 1));
  lineCount--;
}

static Line *openLine(int user) {
  for (int i = lineCount - 1; i >= 0; i--) {
    if (lines[i].user == user && lines[i].open) return &lines[i];
  }
  return nullptr;
}

static Line *startLine(int user) {
  if (lineCount == MAX_LINES) removeLine(0);
  int at = lineCount;
  if (at > 0 && lines[at - 1].open && lines[at - 1].user == me()) at--;
  memmove(lines + at + 1, lines + at, sizeof(Line) * (lineCount - at));
  lineCount++;
  lines[at] = {};
  lines[at].user = user;
  lines[at].open = true;
  lines[at].touched = millis();
  return &lines[at];
}

static void tickerPut(int user, char c) {
  if (c == CHAR_LINE_BREAK) c = ' ';
  if (c == ' ') {  // spaces don't stack, and don't interrupt someone else
    if (tickerCount == 0) return;
    const TickerChar &last = ticker[tickerCount - 1];
    if (last.c == ' ' || last.user != user) return;
  }
  if (tickerCount == TICKER_LEN) {
    memmove(ticker, ticker + 1, sizeof(TickerChar) * (TICKER_LEN - 1));
    tickerCount--;
  }
  ticker[tickerCount++] = {(uint8_t)user, c};
}

void termPut(int user, char c) {
  tickerPut(user, c);
  dirty = true;

  Line *line = openLine(user);
  if (c == CHAR_LINE_BREAK) {
    if (line && line->len > 0) {
      line->open = line->keyOn = false;
      if (line->text[line->len - 1] == ' ') line->len--;
    }
    return;
  }
  if (c == ' ' && (!line || line->len == 0 || line->text[line->len - 1] == ' ')) return;

  if (!line) line = startLine(user);
  if (line->len == LINE_CAP) {
    memmove(line->text, line->text + LINE_DROP, LINE_CAP - LINE_DROP);
    line->len -= LINE_DROP;
  }
  line->text[line->len++] = c;
  line->touched = millis();
}

void termKey(int user, bool on) {
  Line *line = openLine(user);
  if (!line && on) line = startLine(user);
  if (!line || line->keyOn == on) return;
  line->keyOn = on;
  line->touched = millis();
  dirty = true;
}

void termCloseLines() {
  for (int i = 0; i < lineCount; i++) lines[i].open = lines[i].keyOn = false;
  dirty = true;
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

static void drawTag(int x, int y, int user) {
  uint16_t color = userColor(user);
  canvas.fillRect(x, y + TAG_DY, TAG_W, TAG_H, color);
  canvas.drawChar(x + TAG_PAD, y + TAG_DY + TAG_PAD, userLetter(user), 0, 0, 1);
}

static void drawText(int x, int y, int user, char c) {
  if (c == ' ') return;
  bool bad = c == CHAR_BAD;
  uint16_t fg = userColor(user), bg = fg;  // same = no background
  if (bad) {
    // Unreadable letters are red, or inverted where there's no red
#if DISPLAY_MONO
    bg = fg;
    fg = 0;
#else
    fg = bg = col(255, 60, 60);
#endif
  }
  canvas.drawChar(x, y, bad ? '?' : c, fg, bg, TERM_TEXT_SIZE);
}

// Where the next character of a wrapped line goes
struct Flow {
  int row = 0, col = settings.radio ? 1 : 0;  // after the letter
  // Cell for c; false if it's a space the wrap makes unnecessary
  bool place(char c, int &r, int &k) {
    if (col == COLS) {
      row++;
      col = 0;
    }
    if (c == ' ' && col == 0) return false;
    r = row;
    k = col++;
    return true;
  }
};

// Rows a line takes, with a cell for its cursor if it's open. Draws it with
// its first row at y0 if draw is set, and sets the cursor's position.
static int layoutLine(const Line &line, bool draw, int y0, int &cx, int &cy) {
  Flow flow;
  int r = 0, k = 0;
  if (draw && settings.radio) drawTag(0, y0, line.user);
  for (int i = 0; i < line.len; i++) {
    if (flow.place(line.text[i], r, k) && draw) {
      drawText(k * CHAR_W, y0 + r * CHAR_H, line.user, line.text[i]);
    }
  }
  if (line.open) {
    flow.place('_', r, k);
    cx = k * CHAR_W;
    cy = y0 + r * CHAR_H;
  }
  return flow.row + 1;
}

static void drawLines(int rows) {
  // Without a line of our own yet, show an empty one to key into
  Line own = {};
  own.user = me();
  own.open = true;
  bool hasOwn = lineCount > 0 && lines[lineCount - 1].open && lines[lineCount - 1].user == me();

  int total = 0, cx = 0, cy = 0;
  for (int i = 0; i < lineCount; i++) total += layoutLine(lines[i], false, 0, cx, cy);
  if (!hasOwn) total++;

  int y = min(0, rows - total) * CHAR_H;  // the newest lines, at the bottom
  for (int i = 0; i < lineCount; i++) {
    y += layoutLine(lines[i], true, y, cx, cy) * CHAR_H;
    if (lines[i].keyOn && lines[i].user != me()) {
      canvas.fillRect(cx, cy + CURSOR_DY, CHAR_W - 2, CURSOR_SIZE, userColor(lines[i].user));
    }
  }
  if (!hasOwn) layoutLine(own, true, y, cx, cy);
  // The last line laid out is ours
  cursorX = cx;
  cursorY = cy + CURSOR_DY;
}

// The end of the ticker, the cursor, then a block at the right edge while
// someone else's key is down
static void drawTicker() {
  static const int SHOWN = COLS - 2;
  struct Cell { uint8_t user; char c; bool tag; };
  Cell cells[TICKER_LEN * 2];
  int n = 0, last = 0;
  for (int i = 0; i < tickerCount; i++) {
    uint8_t user = ticker[i].user;
    if (settings.radio && user != last) {
      cells[n++] = {user, userLetter(user), true};
      last = user;
    }
    cells[n++] = {user, ticker[i].c, false};
  }
  int first = max(0, n - SHOWN);
  for (int i = first; i < n; i++) {
    int x = (i - first) * CHAR_W;
    if (cells[i].tag) {
      drawTag(x, 0, cells[i].user);
    } else {
      drawText(x, 0, cells[i].user, cells[i].c);
    }
  }
  cursorX = (n - first) * CHAR_W;
  cursorY = CURSOR_DY;
  for (int i = 0; i < lineCount; i++) {
    if (!lines[i].keyOn || lines[i].user == me()) continue;
    canvas.fillRect(SCREEN_W - CHAR_W / 2, CURSOR_DY, CHAR_W / 2, CURSOR_SIZE, userColor(lines[i].user));
  }
}

// Lines with nothing but a cursor go away once it's been still for a while
static void dropEmptyLines() {
  for (int i = lineCount - 1; i >= 0; i--) {
    const Line &l = lines[i];
    if (l.len > 0 || (l.open && (l.keyOn || millis() - l.touched < EMPTY_LINE_MS))) continue;
    removeLine(i);
    dirty = true;
  }
}

// Full redraw when content changed; otherwise just the cursor when the
// matrix changed, which is fast enough to follow every animation step
void termRefresh() {
  dropEmptyLines();
  bool matrixChanged = mxTakeChanged();
  if (!dirty) {
    if (matrixChanged) {
      drawCursor(cursorX, cursorY);
      displayPushRect(cursorX, cursorY, CURSOR_SIZE, CURSOR_SIZE);
    }
    return;
  }
  dirty = false;

  canvas.fillScreen(0);
  canvas.setTextWrap(false);
  if (settings.chart) {
    drawTicker();
    chartDraw(CHAR_H, SCREEN_H - CHAR_H, prefix);
  } else {
    int h = SCREEN_H - (footerShown() ? FOOTER_H : 0);
    drawLines(h / CHAR_H);
  }
  drawCursor(cursorX, cursorY);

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
