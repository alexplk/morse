#include "reader.h"

#include <string.h>

namespace reader {

void Reader::scroll(int8_t by) {
  const int32_t to = first_ + by * (ROWS / 2);
  first_ = (uint16_t)(to < 0 ? 0 : to);  // fill() keeps it from running past the end
}

// Copies the row starting at `at` (up to ROW_CHARS), and returns where the next starts.
static const char *takeRow(const char *at, char *row, float (*widthOf)(char), float width) {
  float w = 0;
  uint8_t n = 0;
  const char *afterSpace = nullptr;
  uint8_t atSpace = 0;
  for (;; at++) {
    if (!*at || *at == '\n') {
      row[n] = 0;
      return *at ? at + 1 : at;
    }
    if (*at == '\r') continue;
    const char c = *at == '\t' ? ' ' : *at;
    w += widthOf(c);
    if (n && (w > width || n == ROW_CHARS)) {
      row[afterSpace ? atSpace : n] = 0;
      return afterSpace ? afterSpace : at;
    }
    row[n++] = c;
    if (c == ' ') {
      afterSpace = at + 1;
      atSpace = n;
    }
  }
}

void Reader::fill(View &v, float (*widthOf)(char), float width) {
  char row[ROW_CHARS + 1];
  v.total = 0;
  // Empty lines at the end aren't worth scrolling to.
  const char *end = text_ + strlen(text_);
  while (end > text_ && (end[-1] == '\n' || end[-1] == '\r' || end[-1] == ' ')) end--;
  for (const char *at = text_; at < end; v.total++) at = takeRow(at, row, widthOf, width);
  const uint16_t last = v.total > ROWS ? v.total - ROWS : 0;
  if (first_ > last) first_ = last;
  v.first = first_;
  memset(v.rows, 0, sizeof(v.rows));
  const char *at = text_;
  for (uint16_t i = 0; i < first_ + ROWS && at < end; i++) at = takeRow(at, i < first_ ? row : v.rows[i - first_], widthOf, width);
}

}  // namespace reader
