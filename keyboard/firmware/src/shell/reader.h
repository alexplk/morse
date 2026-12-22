// The config app: the config file as it is, to scroll through. No I/O.

#pragma once
#include <stdint.h>

#include "../config/config.h"

namespace reader {

static const uint8_t ROWS = 12;  // that fit on the screen
static const uint8_t ROW_CHARS = 48;

struct View {
  char rows[ROWS][ROW_CHARS + 1];
  uint16_t first, total;  // the first row shown, and how many there are
};

class Reader {
 public:
  // Fill text() with up to MAX_TEXT characters, then setLength().
  char *text() { return text_; }
  void setLength(uint16_t len) { text_[len] = 0; }
  void top() { first_ = 0; }
  // Half a screen up (-1) or down (1).
  void scroll(int8_t by);
  // Wraps long lines at `width`, by the width of each character. Stops at the end.
  void fill(View &view, float (*widthOf)(char), float width);

 private:
  char text_[config::MAX_TEXT + 1] = "";
  uint16_t first_ = 0;
};

}  // namespace reader
