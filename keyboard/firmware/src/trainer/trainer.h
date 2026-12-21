// The trainer: what the screen shows while typing. Follows the interpreter's state
// and output, keeps the typed text and the cheat sheet page. No drawing and no I/O
// (see draw.h), so it is tested on the host.

#pragma once
#include <stdint.h>

#include "../engine/engine.h"

namespace trainer {

static const uint8_t SHEET_PAGES = 3;
static const uint8_t TEXT_MAX = 200;

// Everything the screen shows.
struct View {
  char text[TEXT_MAX + 1];
  uint8_t cursor;     // position in text
  uint8_t held;       // bit i: key i is down
  char elements[16];  // '.' and '-' of the letter in progress, or of the last one typed
  uint8_t keyed;      // how many of them were keyed; the rest is filled in by numbers mode
  char letter;        // what they make, or 0
  bool done;          // the letter was typed (drawn dimmed)
  int8_t mode;        // index in the layout's modes, or -1
  uint8_t mods;       // kb::MOD_ bits held
  int8_t page;        // cheat sheet page, or -1 when closed
  char notice[40];    // short message in place of the letter, or empty
};

class Trainer {
 public:
  explicit Trainer(const kb::Layout &layout) : layout_(layout) { reset(); }
  void reset();
  // After every interpreter step or timeout, with what it typed.
  void update(const kb::State &state, const kb::Output &out);
  // Shows a short message until the next key, or until it is set to "".
  void notice(const char *text);
  const View &view() const { return view_; }

 private:
  void type(char c, uint8_t mods);
  void insert(char c);
  void erase(uint8_t from, uint8_t to);
  uint8_t lineStart() const;
  uint8_t lineEnd() const;
  uint8_t wordStart() const;
  uint8_t wordEnd() const;

  const kb::Layout &layout_;
  View view_;
  uint8_t lastPage_;
};

}  // namespace trainer
