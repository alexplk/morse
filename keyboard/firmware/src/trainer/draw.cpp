#include "draw.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifdef ARDUINO
#include <Arduino.h>
#else
#define PROGMEM
#define _ADAFRUIT_GFX_H  // the font only needs gfxfont.h
#endif
#include <gfxfont.h>
#include <Fonts/FreeSansBold24pt7b.h>

#include "sheet.h"

namespace trainer {

namespace {

struct Color {
  uint8_t r, g, b;
};
const Color WHITE{255, 255, 255};
const Color MUTED{139, 148, 163};
const Color FAINT{89, 97, 110};
const Color KEY{29, 34, 43};
const Color PAIR{56, 65, 79};      // behind a two-element key on the cheat sheet
const Color COMMIT{95, 179, 255};  // the commit chevrons
const Color DOWN{61, 220, 151};    // pressed keys, the letter
const Color ON_DOWN{6, 34, 22};
const Color MODE{255, 180, 84};

uint16_t *fb;

// alpha: 0..1
inline void blend(int x, int y, Color c, float alpha) {
  if (alpha <= 0 || x < 0 || y < 0 || x >= WIDTH || y >= HEIGHT) return;
  uint16_t &px = fb[y * WIDTH + x];
  int r = c.r, g = c.g, b = c.b;
  if (alpha < 1) {
    const uint16_t v = (uint16_t)(px << 8 | px >> 8);
    const int a = (int)(alpha * 256);
    const int r0 = (v >> 11) << 3, g0 = ((v >> 5) & 63) << 2, b0 = (v & 31) << 3;
    r = r0 + (((r - r0) * a) >> 8);
    g = g0 + (((g - g0) * a) >> 8);
    b = b0 + (((b - b0) * a) >> 8);
  }
  const uint16_t v = (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
  px = (uint16_t)(v << 8 | v >> 8);
}

// A line with round ends, radius r. With both ends the same, a dot.
void stroke(float x0, float y0, float x1, float y1, float r, Color c) {
  const float dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy;
  const int left = (int)floorf(fminf(x0, x1) - r - 1), right = (int)ceilf(fmaxf(x0, x1) + r + 1);
  const int top = (int)floorf(fminf(y0, y1) - r - 1), bottom = (int)ceilf(fmaxf(y0, y1) + r + 1);
  for (int y = top; y <= bottom; y++) {
    for (int x = left; x <= right; x++) {
      const float px = x + 0.5f - x0, py = y + 0.5f - y0;
      float t = len2 > 0 ? (px * dx + py * dy) / len2 : 0;
      t = t < 0 ? 0 : t > 1 ? 1 : t;
      const float ex = px - t * dx, ey = py - t * dy;
      blend(x, y, c, r + 0.5f - sqrtf(ex * ex + ey * ey));
    }
  }
}

void roundRect(float x, float y, float w, float h, float r, Color c) {
  for (int j = (int)y; j < (int)ceilf(y + h); j++) {
    for (int i = (int)x; i < (int)ceilf(x + w); i++) {
      const float px = i + 0.5f, py = j + 0.5f;
      const float dx = fmaxf(fmaxf(x + r - px, px - (x + w - r)), 0);
      const float dy = fmaxf(fmaxf(y + r - py, py - (y + h - r)), 0);
      blend(i, j, c, dx > 0 && dy > 0 ? r + 0.5f - sqrtf(dx * dx + dy * dy) : 1);
    }
  }
}

// --- Text ---------------------------------------------------------------------
// One 1-bit font, scaled down with smooth edges to any size. Sizes are the height
// of a capital in pixels.

const GFXfont &FONT = FreeSansBold24pt7b;

const GFXglyph *glyphOf(char c) {
  return (uint8_t)c < FONT.first || (uint8_t)c > FONT.last ? nullptr : &FONT.glyph[(uint8_t)c - FONT.first];
}

float scaleFor(float cap) { return cap / glyphOf('H')->height; }

float advance(char c, float cap) {
  const GFXglyph *g = glyphOf(c);
  return g ? g->xAdvance * scaleFor(cap) : 0;
}

float textWidth(const char *s, float cap) {
  float w = 0;
  for (; *s; s++) w += advance(*s, cap);
  return w;
}

void letter(char c, float x, float baseline, float cap, Color color) {
  const GFXglyph *g = glyphOf(c);
  if (!g || !g->width) return;
  const float k = scaleFor(cap), inv = 1 / k;
  const float left = x + g->xOffset * k, top = baseline + (g->yOffset + 1) * k;
  const uint8_t *bits = FONT.bitmap + g->bitmapOffset;
  const int right = (int)ceilf(left + g->width * k), bottom = (int)ceilf(top + g->height * k);
  for (int py = (int)floorf(top); py < bottom; py++) {
    for (int px = (int)floorf(left); px < right; px++) {
      int hits = 0;
      for (int j = 0; j < 4; j++) {
        const float gy = (py + (j + 0.5f) / 4 - top) * inv;
        if (gy < 0 || gy >= g->height) continue;
        for (int i = 0; i < 4; i++) {
          const float gx = (px + (i + 0.5f) / 4 - left) * inv;
          if (gx < 0 || gx >= g->width) continue;
          const int bit = (int)gy * g->width + (int)gx;
          hits += (bits[bit >> 3] >> (7 - (bit & 7))) & 1;
        }
      }
      if (hits) blend(px, py, color, hits / 16.0f);
    }
  }
}

void text(const char *s, float x, float baseline, float cap, Color c) {
  for (; *s; s++) {
    letter(*s, x, baseline, cap, c);
    x += advance(*s, cap);
  }
}

// --- Key glyphs -----------------------------------------------------------------
// Centred on x, y. u is the radius of a dot; everything else scales with it.

void dot(float x, float y, float u, Color c) { stroke(x, y, x, y, u, c); }
void dash(float x, float y, float u, Color c) { stroke(x - u * 1.6f, y, x + u * 1.6f, y, u, c); }

// Points right (1, 0), up (0, -1) and so on; h is half its width.
void chevron(float x, float y, float h, int dx, int dy, float r, Color c) {
  const float tx = x + dx * h / 2, ty = y + dy * h / 2;  // tip
  const float bx = x - dx * h / 2, by = y - dy * h / 2;  // middle of the open end
  stroke(bx - dy * h, by - dx * h, tx, ty, r, c);
  stroke(tx, ty, bx + dy * h, by + dx * h, r, c);
}

void morse(const char *code, float x, float y, float u, Color c) {
  if (strcmp(code, ".") == 0) {
    dot(x, y, u, c);
  } else if (strcmp(code, "-") == 0) {
    dash(x, y, u, c);
  } else if (strcmp(code, ".-") == 0) {
    dot(x - u * 3.6f, y, u, c);
    dash(x + u * 1.6f, y, u, c);
  } else if (strcmp(code, "-.") == 0) {
    dash(x - u * 1.6f, y, u, c);
    dot(x + u * 3.6f, y, u, c);
  }
}

void commitGlyph(bool twice, float x, float y, float u, Color c) {
  const float h = u * 2.4f, r = u * 0.55f;
  if (!twice) return chevron(x, y, h, 0, 1, r, c);
  chevron(x, y - u * 1.4f, h, 0, -1, r, c);
  chevron(x, y + u * 1.8f, h, 0, -1, r, c);
}

// Lines through n points, offset by x, y.
void outline(const float (*p)[2], uint8_t n, float x, float y, float r, Color c) {
  for (uint8_t i = 0; i + 1 < n; i++) stroke(x + p[i][0], y + p[i][1], x + p[i + 1][0], y + p[i + 1][1], r, c);
}

void cross(float x, float y, float h, float r, Color c) {
  stroke(x - h, y - h, x + h, y + h, r, c);
  stroke(x + h, y - h, x - h, y + h, r, c);
}

const float SHIFT_SHAPE[][2] = {{0, -10}, {10, 0}, {4.5f, 0}, {4.5f, 8}, {-4.5f, 8}, {-4.5f, 0}, {-10, 0}, {0, -10}};
const float BACKSPACE_SHAPE[][2] = {{-14, 0}, {-6, -9}, {12, -9}, {12, 9}, {-6, 9}, {-14, 0}};

// What a key of the pad does. base: its action outside any mode.
void action(const kb::Action &a, const kb::Action &base, float x, float y, Color c) {
  switch (a.type) {
    case kb::Type::Elements: return morse(a.value, x, y, 3.4f, c);
    case kb::Type::Commit: return commitGlyph(a.repeat != kb::Repeat::None, x, y, 3.4f, c);
    case kb::Type::Hold: return outline(SHIFT_SHAPE, 8, x, y, 1.3f, c);
    case kb::Type::Exit: return cross(x, y, 7, 1.8f, c);
    case kb::Type::Key:
      switch (a.value[0]) {
        case kb::KEY_LEFT: return chevron(x, y, 8, -1, 0, 1.8f, c);
        case kb::KEY_RIGHT: return chevron(x, y, 8, 1, 0, 1.8f, c);
        case kb::KEY_DOWN: return commitGlyph(false, x, y, 3.4f, c);
        case kb::KEY_UP:  // the double commit key keeps its own chevrons
          if (base.type == kb::Type::Commit && base.repeat != kb::Repeat::None) return commitGlyph(true, x, y, 3.4f, c);
          return chevron(x, y, 8, 0, -1, 1.8f, c);
        case kb::BACKSPACE:
          outline(BACKSPACE_SHAPE, 6, x, y, 1.3f, c);
          return cross(x + 3, y, 4, 1.3f, c);
        default: return;
      }
    default: return;
  }
}

// --- Typing view ------------------------------------------------------------------

const float TEXT_X = 24, TEXT_CAP = 17, TEXT_W = 234;

// The end of the line starting at `at`: after a newline, or after the last space that fits.
int lineEnd(const char *s, int at) {
  float w = 0;
  int space = -1;
  for (int i = at; s[i]; i++) {
    if (s[i] == '\n') return i + 1;
    w += advance(s[i], TEXT_CAP);
    if (s[i] == ' ') space = i;  // a space may hang over the edge
    else if (w > TEXT_W && i > at) return space >= 0 ? space + 1 : i;
  }
  return (int)strlen(s);
}

// Two lines of the text: the one the cursor is on and the one before it.
void typedText(const View &v) {
  const int len = (int)strlen(v.text);
  int before = 0, line = 0;
  for (;;) {
    const int end = lineEnd(v.text, line);
    const bool more = end < len || (end > line && v.text[end - 1] == '\n');
    if (v.cursor < end || !more) break;
    before = line;
    line = end;
  }
  int at = line ? before : 0;
  for (int row = 0; row < 2; row++) {
    const int end = lineEnd(v.text, at);
    const bool lastRow = row == 1 || (end == len && !(end > at && v.text[end - 1] == '\n'));
    const float y = 40 + row * 30;
    float x = TEXT_X;
    for (int i = at; i <= end; i++) {
      if (i == v.cursor && (i < end || lastRow)) stroke(x, y - 18, x, y + 2, 1.2f, COMMIT);
      if (i == end || v.text[i] == '\n') continue;
      letter(v.text[i], x, y, TEXT_CAP, WHITE);
      x = fminf(x + advance(v.text[i], TEXT_CAP), TEXT_X + TEXT_W);
    }
    if (lastRow) break;
    at = end;
  }
}

void modeName(const View &v, const kb::Mode &mode) {
  text(mode.name, TEXT_X, 111, 15, MODE);
  char s[24] = "";
  if (v.mods & kb::MOD_CTRL) strcat(s, "ctrl ");
  if (v.mods & kb::MOD_SHIFT) strcat(s, "shift ");
  if (v.mods & kb::MOD_ALT) strcat(s, "opt ");
  if (v.mods & kb::MOD_CMD) strcat(s, "cmd ");
  if (!s[0]) return;
  s[strlen(s) - 1] = 0;
  text(s, 256 - textWidth(s, 11), 110, 11, WHITE);
}

void letterInProgress(const View &v, const kb::Mode *mode) {
  if (mode && (!mode->untilRelease || v.done || !v.elements[0])) return modeName(v, *mode);
  float units = 0;
  for (const char *e = v.elements; *e; e++) units += (*e == '-' ? 5.2f : 2) + 1.4f;
  const float u = fminf(6, 192 / fmaxf(units, 1));  // long codes shrink to fit
  float x = TEXT_X;
  for (uint8_t i = 0; v.elements[i]; i++) {
    const bool isDash = v.elements[i] == '-';
    const float w = (isDash ? 5.2f : 2) * u;
    const Color c = v.done ? MUTED : i < v.keyed ? WHITE : FAINT;
    if (isDash) dash(x + w / 2, 104, u, c);
    else dot(x + w / 2, 104, u, c);
    x += w + 1.4f * u;
  }
  if (v.letter) letter(v.letter, 256 - advance(v.letter, 27), 117, 27, v.done ? MUTED : DOWN);
}

void pad(const View &v, const kb::Layout &layout, const kb::Mode *mode) {
  for (uint8_t k = 0; k < layout.keyCount; k++) {
    const kb::Key &key = layout.keys[k];
    const kb::Action &base = key.layers[kb::BASE];
    const kb::Action *a = &base;
    if (mode && !(mode->untilRelease && k == mode->prefix)) {
      a = &mode->keys[k];
      if (v.mods && mode->whenModified && mode->whenModified[k].type != kb::Type::Inherit) a = &mode->whenModified[k];
    }
    const bool down = (v.held >> k) & 1;
    const float x = 20 + (key.col - 1) * 82, y = 134 + (key.row - 1) * 48;
    roundRect(x, y, 76, 44, 9, down ? DOWN : KEY);
    action(*a, base, x + 38, y + 22, down ? ON_DOWN : mode ? MODE : base.type == kb::Type::Commit ? COMMIT : WHITE);
  }
}

// --- Cheat sheet ------------------------------------------------------------------

struct Page {
  uint8_t first, count, rows;
  float x[3], y, step, cap;
};
const Page PAGES[SHEET_PAGES] = {
  {0, 18, 6, {20, 102, 184}, 38, 32, 12},   // A to R
  {18, 18, 6, {18, 97, 175}, 38, 32, 12},   // S to Z, numbers
  {36, 18, 9, {34, 154, 0}, 30, 23, 11},    // symbols
};

void sheet(uint8_t page, const kb::Layout &layout) {
  const Page &p = PAGES[page];
  const float u = 1.75f;
  for (uint8_t i = 0; i < p.count; i++) {
    const SheetRow &row = SHEET[p.first + i];
    const float x = p.x[i / p.rows], y = p.y + (i % p.rows) * p.step;
    letter(row.ch, x + 7 - advance(row.ch, p.cap) / 2, y + p.cap / 2, p.cap, WHITE);
    float q = x + 19;
    for (const char *k = row.keys; *k; k++) {
      const kb::Action &a = layout.keys[*k - '0'].layers[kb::BASE];
      if (a.type == kb::Type::Commit) {
        commitGlyph(a.repeat != kb::Repeat::None, q + 5, y, u, COMMIT);
        q += 13.5f;
        continue;
      }
      const bool pair = strlen(a.value) > 1;
      const float w = pair ? 17 : a.value[0] == '-' ? 10 : 6;
      if (pair) roundRect(q - 1, y - 6, w + 2, 12, 4, PAIR);
      morse(a.value, q + w / 2 + (pair ? (a.value[0] == '.' ? 1 : -1) : 0), y, u, WHITE);
      q += w + 3.5f;
    }
  }
}

const Page CHART[] = {
  {0, 26, 9, {20, 102, 184}, 30, 23, 11},   // letters
  {26, 18, 9, {34, 154, 0}, 30, 23, 11},    // numbers, symbols
  {44, 10, 9, {34, 154, 0}, 30, 23, 11},    // symbols
};

void pageDots(uint8_t page, uint8_t pages) {
  for (uint8_t i = 0; i < pages; i++) dot(126 + i * 14, 230, i == page ? 3 : 2, i == page ? WHITE : FAINT);
}

void clear(uint16_t *frame) {
  fb = frame;
  memset(fb, 0, WIDTH * HEIGHT * sizeof(uint16_t));
}

void notice(const char *s) { text(s, TEXT_X, 110, fminf(13, 13 * 232 / textWidth(s, 13)), MODE); }

void centred(const char *s, float baseline, float cap, Color c) {
  cap = fminf(cap, cap * 236 / fmaxf(textWidth(s, cap), 1));
  text(s, (WIDTH - textWidth(s, cap)) / 2, baseline, cap, c);
}

void centredAt(const char *s, float x, float baseline, float cap, Color c) {
  text(s, x - textWidth(s, cap) / 2, baseline, cap, c);
}

}  // namespace

void drawChart(uint8_t page, uint16_t *frame) {
  clear(frame);
  const uint8_t pages = sizeof(CHART) / sizeof(CHART[0]);
  if (page >= pages) return;
  const Page &p = CHART[page];
  for (uint8_t i = 0; i < p.count; i++) {
    const char ch = SHEET[p.first + i].ch;
    const float x = p.x[i / p.rows], y = p.y + (i % p.rows) * p.step;
    letter(ch, x + 7 - advance(ch, p.cap) / 2, y + p.cap / 2, p.cap, WHITE);
    float q = x + 19;
    for (const char *e = kb::encode(ch); e && *e; e++) {
      const float w = *e == '-' ? 10 : 4;
      if (*e == '-') dash(q + w / 2, y, 1.9f, COMMIT);
      else dot(q + w / 2, y, 1.9f, COMMIT);
      q += w + 4;
    }
  }
  pageDots(page, pages);
}

void drawMessage(const char *title, const char *detail, uint16_t *frame) {
  clear(frame);
  centred(title, 122, 24, WHITE);
  centred(detail, 154, 13, MUTED);
}

static const float ROW_CAP = 10;
float charWidth(char c) { return advance(c, ROW_CAP); }

void drawText(const reader::View &v, uint16_t *frame) {
  clear(frame);
  if (!v.total) centred("Empty", 122, 24, WHITE);
  for (uint8_t i = 0; i < reader::ROWS; i++) {
    const char *row = v.rows[i];
    while (*row == ' ') row++;
    text(v.rows[i], 20, 21 + i * 17, ROW_CAP, *row == '/' ? COMMIT : WHITE);
  }
  if (v.total > reader::ROWS) {  // how far down
    const float h = 170.0f * reader::ROWS / v.total, y = 30 + 170.0f * v.first / v.total;
    stroke(270, 30, 270, 200, 1, KEY);
    stroke(270, y, 270, y + h, 1.5f, MUTED);
  }
  // The keys, small, in one line.
  const float y = 226;
  morse(".-", 62, y, 2, MUTED);
  cross(80, y, 4, 1.1f, MUTED);
  if (v.total <= reader::ROWS) return;
  commitGlyph(true, 140, y, 1.9f, v.first ? COMMIT : KEY);
  commitGlyph(false, 164, y, 1.9f, v.first + reader::ROWS < v.total ? COMMIT : KEY);
}

// A speaker, facing right, centred a little left of x.
static void speaker(float x, float y, Color c) {
  static const float SHAPE[][2] = {{-9, -3.5f}, {-5, -3.5f}, {0, -8}, {0, 8}, {-5, 3.5f}, {-9, 3.5f}, {-9, -3.5f}};
  outline(SHAPE, 7, x, y, 1.3f, c);
}

static void triangle(float x, float y, float w, Color c) {  // pointing right
  stroke(x, y - w, x, y + w, 1.4f, c);
  stroke(x, y - w, x + w * 1.4f, y, 1.4f, c);
  stroke(x, y + w, x + w * 1.4f, y, 1.4f, c);
}

static void mediaGlyph(const char *what, float x, float y, Color c) {
  if (!strcmp(what, "play")) {
    triangle(x - 12, y, 7, c);
    stroke(x + 6, y - 7, x + 6, y + 7, 1.6f, c);
    stroke(x + 12, y - 7, x + 12, y + 7, 1.6f, c);
  } else if (!strcmp(what, "next") || !strcmp(what, "previous")) {
    const float d = what[0] == 'n' ? 1 : -1;
    chevron(x - 7 * d, y, 6, (int)d, 0, 1.5f, c);
    chevron(x + 1 * d, y, 6, (int)d, 0, 1.5f, c);
    stroke(x + 9 * d, y - 7, x + 9 * d, y + 7, 1.5f, c);
  } else {
    speaker(x - 2, y, c);
    if (!strcmp(what, "mute")) return cross(x + 9, y, 4, 1.3f, c);
    stroke(x + 5, y, x + 13, y, 1.3f, c);
    if (!strcmp(what, "louder")) stroke(x + 9, y - 4, x + 9, y + 4, 1.3f, c);
  }
}

void drawBattery(const battery::Reading &r, uint16_t *frame) {
  const Color LOW_CHARGE{255, 107, 107};
  clear(frame);
  const bool known = battery::readable(r);
  const uint8_t percent = known ? battery::percent(r.millivolts) : 0;
  // The battery: an outline, its tip, and how full it is.
  roundRect(85, 48, 104, 50, 11, MUTED);
  roundRect(88, 51, 98, 44, 8, Color{0, 0, 0});
  roundRect(191, 64, 6, 18, 3, MUTED);
  if (known) roundRect(92, 55, fmaxf(10, 90 * percent / 100.0f), 36, 5, percent > 15 ? DOWN : LOW_CHARGE);
  char s[32];
  if (known) snprintf(s, sizeof(s), "%u%%", percent);
  centred(known ? s : "USB power", 150, 30, WHITE);
  if (known) snprintf(s, sizeof(s), "%u.%02u V%s", r.millivolts / 1000, r.millivolts % 1000 / 10, r.usb ? ", USB is in" : "");
  centred(known ? s : "unplug to read the battery", 182, 14, MUTED);
}

void drawKeys(const char *title, const char *detail, const char *hint, const char (*keys)[24], bool media, uint8_t held,
              const kb::Layout &layout, uint16_t *frame) {
  clear(frame);
  centred(title, detail[0] ? 66 : 80, 24, WHITE);
  centred(detail, 94, 14, MUTED);
  centred(hint, 120, 11, FAINT);
  for (uint8_t k = 0; k < layout.keyCount && k < 6; k++) {
    const kb::Key &key = layout.keys[k];
    const bool down = (held >> k) & 1;
    const float x = 20 + (key.col - 1) * 82, y = 134 + (key.row - 1) * 48;
    roundRect(x, y, 76, 44, 9, down ? DOWN : KEY);
    const Color c = down ? ON_DOWN : WHITE;
    if (media) {
      mediaGlyph(keys[k], x + 38, y + 22, c);
      continue;
    }
    // Long labels (chords) shrink to fit.
    const float cap = fminf(12, 12 * 68 / fmaxf(textWidth(keys[k], 12), 1));
    text(keys[k], x + 38 - textWidth(keys[k], cap) / 2, y + 22 + cap / 2, cap, c);
  }
}

void drawPairs(const pairs::View &v, const kb::Layout &layout, uint16_t *frame) {
  clear(frame);
  if (v.title[0]) {
    centred(v.title, v.detail[0] ? 66 : 80, 24, WHITE);
    centred(v.detail, 94, 14, MUTED);
  }
  for (uint8_t i = 0; i < v.count; i++) {
    const pairs::View::Row &row = v.rows[i];
    const float y = 13 + i * 28;
    if (row.selected) roundRect(20, y, 240, 27, 8, PAIR);
    text(row.key, 30, y + 19, 13, COMMIT);
    text(row.name, 56, y + 19, 13, row.selected ? WHITE : MUTED);
    const char *state = row.paired ? "paired" : "not paired";
    text(state, 250 - textWidth(state, 10), y + 18, 10, row.paired ? DOWN : FAINT);
  }
  if (v.more[0]) chevron(140, 7, 4, 0, -1, 1, MUTED);
  if (v.more[1]) chevron(140, 128, 4, 0, 1, 1, MUTED);

  for (uint8_t k = 0; k < layout.keyCount; k++) {
    const kb::Key &key = layout.keys[k];
    const bool down = (v.held >> k) & 1;
    const float x = 20 + (key.col - 1) * 82, y = 134 + (key.row - 1) * 48, cx = x + 38, cy = y + 22;
    roundRect(x, y, 76, 44, 9, down ? DOWN : KEY);
    const Color c = down ? ON_DOWN : MODE;
    if (v.asking) {
      if (k == 3) centredAt("yes", cx, cy + 7, 14, c);
      if (k == 5) centredAt("no", cx, cy + 7, 14, c);
      continue;
    }
    switch (k) {
      case 0: cross(cx, cy, 7, 1.8f, c); break;
      case 1: commitGlyph(true, cx, cy, 3.4f, c); break;
      case 3: centredAt("new", cx, cy + 6, 13, c); break;
      case 4: commitGlyph(false, cx, cy, 3.4f, c); break;
      case 5:
        if (v.count) centredAt("delete", cx, cy + 6, 13, c);
        break;
      default: break;
    }
  }
}

void draw(const View &v, const kb::Layout &layout, uint16_t *frame, const char *title, const char *detail, const char *hint) {
  clear(frame);
  if (v.page >= 0) {
    sheet((uint8_t)v.page, layout);
    return pageDots((uint8_t)v.page, SHEET_PAGES);
  }
  const kb::Mode *mode = v.mode >= 0 ? &layout.modes[v.mode] : nullptr;
  pad(v, layout, mode);
  if (title[0]) {
    const bool two = detail[0] != 0;
    centred(title, two ? 66 : 80, 24, WHITE);
    centred(detail, 94, 14, MUTED);
    if (v.notice[0]) centred(v.notice, 120, 11, MODE);
    else centred(hint, 120, 11, FAINT);
    return;
  }
  typedText(v);
  if (v.notice[0]) notice(v.notice);
  else letterInProgress(v, mode);
}

}  // namespace trainer
