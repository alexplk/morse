#include "ui/terminal.h"
#include "config/constants.h"
#include "drivers/display.h"
#include "config/settings.h"
#include "ui/chart.h"
#include "drivers/matrix.h"
#include "link/protocol.h"
#include "link/link.h"
#include "drivers/storage.h"
#include "ui/timeline.h"
#include <algorithm>

static const int SCREEN_W = DISPLAY_W, SCREEN_H = DISPLAY_H;
static const int FOOTER_H = 8 * FOOTER_TEXT_SIZE + 2;
static const int FOOTER_CHAR_W = 6 * FOOTER_TEXT_SIZE;

// The margin holds a user's letter, in the small font in a box, beside the first
// row of their line. There's no margin with the radio off.
static const int TAG_PAD = 2, TAG_GAP = 2;
static const int TAG_W = 5 + 2 * TAG_PAD;

// How a line is drawn, in px. Its cursor is a copy of the 5x5 matrix, in blocks
// as big as fit, centred vertically in the row (rounding the gap above up).
struct Style {
  int scale, charW, rowH, textDy;
  int tagPad;       // above and below the letter
  int tagDy;        // box from the top of the row
  int cursorBlock;
  int right;        // margin on the right
  int cursorDy() const { return (rowH - 5 * cursorBlock + 1) / 2; }
};
static const Style LARGE = {
  TERM_TEXT_SIZE, 6 * TERM_TEXT_SIZE, 8 * TERM_TEXT_SIZE, 0,
  TAG_PAD, (7 * TERM_TEXT_SIZE - (7 + 2 * TAG_PAD) + 1) / 2, 8 * TERM_TEXT_SIZE / 5, 0,
};
// Rows leave room for a letter's box and a gap below it
static const Style SMALL = {
  TERM_SMALL_TEXT_SIZE, 6 * TERM_SMALL_TEXT_SIZE, 8 * TERM_SMALL_TEXT_SIZE + 2, 1,
  1, 0, 8 * TERM_SMALL_TEXT_SIZE / 5, 0,
};
// Small, with room on the right for how long ago, such as 20m, and a gap
static const Style READ = {
  SMALL.scale, SMALL.charW, SMALL.rowH, SMALL.textDy,
  SMALL.tagPad, SMALL.tagDy, SMALL.cursorBlock, 3 * SMALL.charW + 2,
};

// One user's line. This device's active line is always the last.
struct Line {
  uint8_t user;
  bool open;
  bool keyOn;        // key is down
  bool keying;       // a letter is in progress, so its cell is taken
  bool space;        // put a space before the next character
  bool large;
  bool restored;     // from before the last reboot
  uint16_t len;
  uint32_t touched;  // last character or signal
  uint32_t before;   // touched before the letter in progress
};
static Line lines[HISTORY_LINES];
static int lineCount = 0;
static char text[HISTORY_CHARS];  // of all lines, in order
static int textLen = 0;
static bool unsaved = false;

// Everyone's characters in order of arrival, for the ticker
struct TickerChar {
  uint8_t user;
  char c;
};
static const int TICKER_LEN = 40;  // more than fit on a line
static TickerChar ticker[TICKER_LEN];
static int tickerCount = 0;
static bool tickerSpace = false;  // put one before the last user's next character

static char footer[48] = "";
static bool footerLeft = false;
static char prefix[16] = "";
static bool dirty = true;

// Where the matrix cursor is
static int cursorX = 0, cursorY = 0, cursorBlock = 0;
static bool cursorShown = false;

// Reading: the first row on screen, and whether that's as far down as it goes,
// in which case new text keeps it there
static int readTop = 0;
static bool readEnd = true;

// The chart takes all the space below the console, so it hides the footer
static bool footerShown() { return settings.extras != EXTRAS_OFF && !settings.chart; }

// A message in the footer goes before the timeline
static bool timelineShown() { return footerShown() && settings.extras == EXTRAS_TIMELINE && !footer[0]; }

static int me() { return settings.userId; }

uint16_t userColor(int user) {
  const Rgb &c = USER_COLORS[(max(user, 1) - 1) % USER_COUNT];
  return col(c.r, c.g, c.b);
}

static int margin() { return settings.radio ? TAG_W + TAG_GAP : 0; }
static int columns(const Style &st) { return (SCREEN_W - margin() - st.right) / st.charW; }

void termBegin() {
  lineCount = textLen = tickerCount = 0;
  dirty = unsaved = true;
}

static int layoutLine(const Line &line, const char *t, const Style &st);

// Start of a line's text
static int textAt(int line) {
  int at = 0;
  for (int i = 0; i < line; i++) at += lines[i].len;
  return at;
}

static void removeText(int at, int n) {
  if (n > 0) unsaved = true;
  memmove(text + at, text + at + n, textLen - at - n);
  textLen -= n;
}

static void removeLine(int i) {
  int at = textAt(i);
  if (lines[i].len > 0) readTop = max(0, readTop - layoutLine(lines[i], text + at, READ));
  removeText(at, lines[i].len);
  memmove(lines + i, lines + i + 1, sizeof(Line) * (lineCount - i - 1));
  lineCount--;
}

// Index of a user's open line, or -1
static int openLine(int user) {
  for (int i = lineCount - 1; i >= 0; i--) {
    if (lines[i].user == user && lines[i].open) return i;
  }
  return -1;
}

static uint32_t age(const Line &line) { return millis() - line.touched; }

// Being keyed. An open line that's been left alone isn't, but still can be added
// to; at this device's speed that takes until its line break.
static bool active(const Line &line) {
  return line.open && (line.keyOn || age(line) < max(LARGE_TEXT_MS, timing.lineBreak));
}

static void moveLine(int from, int to) {
  unsaved = true;
  int at = textAt(from), len = lines[from].len;
  int dest = textAt(to);
  if (to > from) {
    dest += lines[to].len;
    std::rotate(text + at, text + at + len, text + dest);
    std::rotate(lines + from, lines + from + 1, lines + to + 1);
  } else {
    std::rotate(text + dest, text + at, text + at + len);
    std::rotate(lines + to, lines + from, lines + from + 1);
  }
}

// Moves a line that's being added to below everything that isn't, or to the
// bottom if it's ours. Returns its new index.
static int raiseLine(int i) {
  int to = i;
  for (int j = i + 1; j < lineCount; j++) {
    if (lines[i].user == me() || !active(lines[j])) to = j;
  }
  if (to != i) moveLine(i, to);
  return to;
}

// Moves a line above any that were added to since
static void settleLine(int i) {
  int to = i;
  while (to > 0 && age(lines[to - 1]) < age(lines[i])) to--;
  if (to != i) moveLine(i, to);
  dirty = true;
}

static void closeLine(int i) {
  Line &line = lines[i];
  line.open = line.keyOn = line.keying = line.space = false;
  settleLine(i);
}

static int startLine(int user) {
  if (lineCount == HISTORY_LINES) removeLine(0);
  int at = lineCount;
  if (at > 0 && active(lines[at - 1]) && lines[at - 1].user == me()) at--;
  memmove(lines + at + 1, lines + at, sizeof(Line) * (lineCount - at));
  lineCount++;
  lines[at] = {};
  lines[at].user = user;
  lines[at].open = true;
  lines[at].large = true;
  lines[at].touched = millis();
  return at;
}

// Adds to a line, making room by dropping the oldest other line. Returns the
// line's index, which that can change.
static int append(int i, char c) {
  while (textLen == HISTORY_CHARS) {
    if (lineCount == 1) {
      int n = HISTORY_CHARS / 4;
      removeText(0, n);
      lines[0].len -= n;
    } else if (i == 0) {
      removeLine(1);
    } else {
      removeLine(0);
      i--;
    }
  }
  int at = textAt(i) + lines[i].len;
  memmove(text + at + 1, text + at, textLen - at);
  text[at] = c;
  textLen++;
  lines[i].len++;
  unsaved = true;
  return i;
}

static void tickerAdd(int user, char c) {
  if (tickerCount == TICKER_LEN) {
    memmove(ticker, ticker + 1, sizeof(TickerChar) * (TICKER_LEN - 1));
    tickerCount--;
  }
  ticker[tickerCount++] = {(uint8_t)user, c};
}

static void tickerPut(int user, char c) {
  bool sameUser = tickerCount > 0 && ticker[tickerCount - 1].user == user;
  if (c == CHAR_LINE_BREAK || c == ' ') {
    if (sameUser) tickerSpace = true;
    return;
  }
  if (sameUser && tickerSpace) tickerAdd(user, ' ');
  tickerSpace = false;
  tickerAdd(user, c);
}

void termPut(int user, char c) {
  tickerPut(user, c);
  int i = openLine(user);
  if (c == CHAR_LINE_BREAK || c == ' ') {
    if (i < 0 || lines[i].len == 0) return;
    if (c == ' ') lines[i].space = true;
    else closeLine(i);
    return;
  }

  i = i < 0 ? startLine(user) : raiseLine(i);
  if (lines[i].space) i = append(i, ' ');
  i = append(i, c);
  lines[i].space = lines[i].keying = false;
  lines[i].touched = millis();
  dirty = true;
}

void termKey(int user, bool on) {
  int i = openLine(user);
  if (i < 0 && on) i = startLine(user);
  if (i < 0 || lines[i].keyOn == on) return;
  if (on) i = raiseLine(i);
  Line &line = lines[i];
  // This device's cursor is the matrix, so only its place on screen matters
  if (user != me() || (on && !line.keying)) dirty = true;
  line.keyOn = on;
  if (on && !line.keying) {
    line.keying = true;
    line.before = line.touched;
  }
  line.touched = millis();
}

void termKeyCancel(int user) {
  int i = openLine(user);
  if (i < 0) return;
  Line &line = lines[i];
  if (line.keying) line.touched = line.before;
  line.keyOn = line.keying = false;
  if (line.len == 0) removeLine(i);
  else settleLine(i);
  dirty = true;
}

void termCloseLines() {
  for (int i = 0; i < lineCount; i++) {
    lines[i].open = lines[i].keyOn = lines[i].keying = lines[i].space = false;
  }
  tickerSpace = false;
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

static void drawCursor() {
  if (!cursorShown) return;
  const int x = cursorX, y = cursorY, block = cursorBlock;
  canvas.fillRect(x, y, 5 * block, 5 * block, 0);
  for (int r = 0; r < 5; r++) {
    for (int c = 0; c < 5; c++) {
      uint32_t p = mxGet(r + 1, c + 1);
      if (!p) continue;
      int bx = x + c * block, by = y + r * block;
#if DISPLAY_MONO
      // No shades: a block's size shows its brightness, and any lit block is
      // at least 2px, if it can be, so dim blinks stay visible
      int level = min(255, (int)(p >> 16 & 255) + (int)(p >> 8 & 255) + (int)(p & 255));
      int size = max(min(2, block), (level * block + 127) / 255);
      canvas.fillRect(bx, by, size, size, col(255, 255, 255));
#else
      canvas.fillRect(bx, by, block, block, col(p >> 16, p >> 8, p));
#endif
    }
  }
}

static void drawTag(int x, int y, int user, const Style &st) {
  y += st.tagDy;
  uint16_t color = userColor(user), letter = 0;
  if (user == me()) {  // ours is an outline
    canvas.drawRect(x, y, TAG_W, 7 + 2 * st.tagPad, color);
    letter = color;
  } else {
    canvas.fillRect(x, y, TAG_W, 7 + 2 * st.tagPad, color);
  }
  canvas.drawChar(x + TAG_PAD, y + st.tagPad, userLetter(user), letter, letter, 1);
}

static void drawText(int x, int y, int user, char c, const Style &st) {
  if (c == ' ') return;
  uint16_t color = userColor(user);
  if (c == CHAR_BAD) {  // unreadable letter
    c = '_';
#if !DISPLAY_MONO
    color = col(255, 60, 60);
#endif
  }
  canvas.drawChar(x, y + st.textDy, c, color, color, st.scale);
}

// Where the next character of a wrapped line goes
struct Flow {
  int cols, row = 0, col = 0;
  // Cell for c; false if it's a space the wrap makes unnecessary
  bool place(char c, int &r, int &k) {
    if (col == cols) {
      row++;
      col = 0;
    }
    if (c == ' ' && col == 0) return false;
    r = row;
    k = col++;
    return true;
  }
};

// Cell of a line's cursor, if it has one
struct Spot {
  bool shown;
  int x, y;
};

// Draws the rows of a line that are entirely within 0..h, with its first row at
// y0. Returns how many rows it has.
static int drawLine(const Line &line, const char *t, const Style &st, int y0, int h, Spot &spot) {
  auto visible = [&](int row) { return y0 + row * st.rowH >= 0 && y0 + (row + 1) * st.rowH <= h; };
  Flow flow = {columns(st)};
  int r = 0, k = 0;
  if (settings.radio && visible(0)) drawTag(0, y0, line.user, st);
  for (int i = 0; i < line.len; i++) {
    if (flow.place(t[i], r, k) && visible(r)) {
      drawText(margin() + k * st.charW, y0 + r * st.rowH, line.user, t[i], st);
    }
  }
  // Only a letter in progress takes up space of its own
  spot.shown = true;
  if (line.keying || line.keyOn) {
    if (line.space) flow.place(' ', r, k);
    flow.place('_', r, k);
  } else if (flow.col < flow.cols) {
    r = flow.row;
    k = flow.col;
  } else {
    spot.shown = false;
  }
  spot.shown &= visible(r);
  spot.x = margin() + k * st.charW;
  spot.y = y0 + r * st.rowH;
  return flow.row + 1;
}

// Rows a line has
static int layoutLine(const Line &line, const char *t, const Style &st) {
  Spot spot;
  return drawLine(line, t, st, 0, 0, spot);
}

static void placeCursor(const Spot &spot, const Style &st) {
  cursorShown = spot.shown;
  cursorX = spot.x;
  cursorY = spot.y + st.cursorDy();
  cursorBlock = st.cursorBlock;
}

// The newest lines that fit in h, the last at the bottom
static void drawLines(int h) {
  Spot spot;
  cursorShown = false;
  if (lineCount == 0) {  // an empty line to key into
    Line own = {};
    own.user = me();
    drawLine(own, text, LARGE, 0, h, spot);
    placeCursor(spot, LARGE);
    return;
  }

  int total = 0;
  const char *t = text;
  for (int i = 0; i < lineCount; t += lines[i++].len) {
    const Style &st = lines[i].large ? LARGE : SMALL;
    total += layoutLine(lines[i], t, st) * st.rowH;
  }
  int y = min(0, h - total);
  t = text;
  for (int i = 0; i < lineCount; t += lines[i++].len) {
    const Line &line = lines[i];
    const Style &st = line.large ? LARGE : SMALL;
    y += drawLine(line, t, st, y, h, spot) * st.rowH;
    if (line.user == me()) {
      placeCursor(spot, st);  // ends up on our newest line
    } else if (line.keyOn && spot.shown) {
      canvas.fillRect(spot.x, spot.y + st.cursorDy(), st.charW - 2, 5 * st.cursorBlock, userColor(line.user));
    }
  }
}

// The end of the ticker, the cursor, then a block at the right edge while
// someone else's key is down
static void drawTicker() {
  struct Cell { uint8_t user; char c; bool tag; };
  static Cell cells[TICKER_LEN * 2 + 2];
  int n = 0, last = 0;
  for (int i = 0; i < tickerCount; i++) {
    uint8_t user = ticker[i].user;
    if (settings.radio && user != last) cells[n++] = {user, userLetter(user), true};
    last = user;
    cells[n++] = {user, ticker[i].c, false};
  }
  // What our letter in progress will put before it
  int own = openLine(me());
  if (own >= 0 && lines[own].keying) {
    if (settings.radio && last != me()) cells[n++] = {(uint8_t)me(), userLetter(me()), true};
    else if (last == me() && tickerSpace) cells[n++] = {(uint8_t)me(), ' ', false};
  }

  int first = max(0, n - (columns(LARGE) - 2));
  if (settings.radio) {
    // The first letter goes in the margin
    if (n > 0 && cells[first].tag) first++;
    drawTag(0, 0, n == 0 ? me() : cells[min(first, n - 1)].user, LARGE);
  }
  int x = margin();
  for (int i = first; i < n; i++, x += LARGE.charW) {
    if (cells[i].tag) {
      drawTag(x, 0, cells[i].user, LARGE);
    } else {
      drawText(x, 0, cells[i].user, cells[i].c, LARGE);
    }
  }
  placeCursor({true, x, 0}, LARGE);
  for (int i = 0; i < lineCount; i++) {
    if (!lines[i].keyOn || lines[i].user == me()) continue;
    int w = LARGE.charW / 2;
    canvas.fillRect(SCREEN_W - w, LARGE.cursorDy(), w, 5 * LARGE.cursorBlock, userColor(lines[i].user));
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

// Finished lines turn small after a while, or once there's anything newer
static void updateSizes() {
  uint32_t newest = UINT32_MAX;
  for (int i = 0; i < lineCount; i++) newest = min(newest, age(lines[i]));
  for (int i = 0; i < lineCount; i++) {
    Line &l = lines[i];
    bool large = l.open ? active(l) : l.large && age(l) < LARGE_TEXT_MS && age(l) <= newest;
    if (l.large == large) continue;
    l.large = large;
    dirty = true;
  }
}

static void drawFooter() {
  if (timelineShown()) {
    // All but the top row, so it's clear of the text
    timelineDraw(SCREEN_H - FOOTER_H + 1, FOOTER_H - 1);
    return;
  }
  // Too wide: keep the end in view and let the start run off the left edge
  int w = (int)strlen(footer) * FOOTER_CHAR_W - FOOTER_TEXT_SIZE;  // without the last gap
  int x = footerLeft && w <= SCREEN_W - 2 ? 1 : SCREEN_W - 2 - w;
  int y = SCREEN_H - 8 * FOOTER_TEXT_SIZE - 1;
  const uint16_t grey = col(140, 140, 140);
  for (const char *p = footer; *p; p++, x += FOOTER_CHAR_W) {
    canvas.drawChar(x, y, *p, grey, grey, FOOTER_TEXT_SIZE);
  }
}

// Full redraw when content changed; otherwise just the cursor when the
// matrix changed, which is fast enough to follow every animation step, and the
// timeline when it moves
void termRefresh() {
  dropEmptyLines();
  updateSizes();
  bool matrixChanged = mxTakeChanged();
  if (!dirty) {
    if (matrixChanged && cursorShown) {
      drawCursor();
      displayPushRect(cursorX, cursorY, 5 * cursorBlock, 5 * cursorBlock);
    }
    if (timelineShown() && timelineDue()) {
      canvas.fillRect(0, SCREEN_H - FOOTER_H, SCREEN_W, FOOTER_H, 0);
      drawFooter();
      displayPushRect(0, SCREEN_H - FOOTER_H, SCREEN_W, FOOTER_H);
    }
    return;
  }
  dirty = false;

  canvas.fillScreen(0);
  canvas.setTextWrap(false);
  if (settings.chart) {
    drawTicker();
    chartDraw(LARGE.rowH, SCREEN_H - LARGE.rowH, prefix);
  } else {
    drawLines(SCREEN_H - (footerShown() ? FOOTER_H : 0));
  }
  drawCursor();

  if (footerShown()) drawFooter();
  displayPush();
}

static const int READ_ROWS = SCREEN_H / READ.rowH;

void termReadOpen() {
  readEnd = true;
  dirty = true;
}

static int readMaxTop() {
  int rows = 0;
  const char *t = text;
  for (int i = 0; i < lineCount; t += lines[i++].len) {
    if (lines[i].len > 0) rows += layoutLine(lines[i], t, READ);
  }
  return max(0, rows - READ_ROWS);
}

void termReadScroll(int rows) {
  int maxTop = readMaxTop();
  readTop = constrain((readEnd ? maxTop : readTop) + rows, 0, maxTop);
  readEnd = readTop == maxTop;
  dirty = true;
}

bool termReadAtEnd() { return readEnd; }

// How long ago, in the largest whole unit. Nothing tells how long the power was
// off.
static void ageLabel(char *label, size_t size, const Line &line) {
  unsigned n = age(line) / 60000;
  if (line.restored) strlcpy(label, "?", size);
  else if (n == 0) strlcpy(label, "<1m", size);
  else if (n < 60) snprintf(label, size, "%um", n);
  else if (n < 24 * 60) snprintf(label, size, "%uh", n / 60);
  else snprintf(label, size, "%ud", n / (24 * 60));
}

// At the right edge
static void drawAge(int y, const char *label) {
  const uint16_t grey = col(140, 140, 140);
  int x = SCREEN_W - (int)strlen(label) * READ.charW + READ.scale;  // without the last gap
  for (const char *p = label; *p; p++, x += READ.charW) {
    canvas.drawChar(x, y + READ.textDy, *p, grey, grey, READ.scale);
  }
}

void termReadRefresh() {
  static uint32_t drawnAt;
  if (!dirty && millis() - drawnAt < 1000) return;  // keeps the times current
  dirty = false;
  drawnAt = millis();
  int maxTop = readMaxTop();
  if (readEnd || readTop > maxTop) readTop = maxTop;
  readEnd = readTop == maxTop;

  canvas.fillScreen(0);
  canvas.setTextWrap(false);
  int y = -readTop * READ.rowH;
  Spot spot;
  char label[8], lastLabel[8] = "";
  const char *t = text;
  for (int i = 0; i < lineCount; t += lines[i++].len) {
    if (lines[i].len == 0) continue;
    int next = y + drawLine(lines[i], t, READ, y, SCREEN_H, spot) * READ.rowH;
    // Only on the first of the lines with the same label, and on the top row,
    // whichever part of a line that is
    ageLabel(label, sizeof(label), lines[i]);
    bool first = strcmp(label, lastLabel) != 0;
    if (y <= 0 && next > 0) drawAge(0, label);
    else if (first && y > 0 && y + READ.rowH <= SCREEN_H) drawAge(y, label);
    strlcpy(lastLabel, label, sizeof(lastLabel));
    y = next;
  }
  if (textLen == 0) {
    const uint16_t grey = col(140, 140, 140);
    int x = 1;
    for (const char *p = "No messages yet"; *p; p++, x += READ.charW) {
      canvas.drawChar(x, READ.textDy, *p, grey, grey, READ.scale);
    }
  }
  displayPush();
}

// Saved as a header, then each line's user, length and text
static const uint8_t SAVE_FORMAT[] = {'M', 1};
static uint8_t saved[sizeof(SAVE_FORMAT) + HISTORY_LINES * 3 + HISTORY_CHARS];

void termLoad() {
  int size = storageRead(saved, sizeof(saved));
  int at = sizeof(SAVE_FORMAT);
  if (size >= at && memcmp(saved, SAVE_FORMAT, at) == 0) {
    while (at + 3 <= size && lineCount < HISTORY_LINES) {
      int user = saved[at], len = saved[at + 1] | saved[at + 2] << 8;
      at += 3;
      if (user < 1 || user > MAX_USER || len > size - at || len > HISTORY_CHARS - textLen) break;
      Line &line = lines[lineCount++];
      line = {};
      line.user = user;
      line.len = len;
      line.restored = true;
      memcpy(text + textLen, saved + at, len);
      textLen += len;
      at += len;
    }
  }
  unsaved = false;
  dirty = true;
}

void termSave() {
  if (!unsaved) return;
  for (int i = 0; i < lineCount; i++) {
    if (lines[i].keyOn || (!lines[i].restored && age(lines[i]) < HISTORY_SAVE_MS)) return;
  }
  unsaved = false;

  int size = sizeof(SAVE_FORMAT);
  memcpy(saved, SAVE_FORMAT, size);
  const char *t = text;
  for (int i = 0; i < lineCount; t += lines[i++].len) {
    const Line &line = lines[i];
    if (line.len == 0) continue;
    saved[size++] = line.user;
    saved[size++] = line.len & 255;
    saved[size++] = line.len >> 8;
    memcpy(saved + size, t, line.len);
    size += line.len;
  }
  uint32_t start = millis();
  bool ok = storageWrite(saved, size);
  Serial.printf("history %s, %d bytes, %lu ms\n", ok ? "saved" : "not saved", size, (unsigned long)(millis() - start));
}
