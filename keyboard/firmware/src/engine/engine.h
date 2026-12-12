// Keypad interpreter, ported from rnd/layouts/web/src/engine/interpreter.ts.
// A reducer: step(layout, state, event) updates the state and appends the text
// it typed. No clock and no I/O, so it builds and is tested on the host too
// (keyboard/tests). Covers the "press" resolve mode; "chord" mode is not ported.

#pragma once
#include <stdint.h>

namespace kb {

// Longest buffer before a letter is force-committed (longest Morse code is 7).
static const uint8_t MAX_CODE = 7;
// Typed when a committed buffer is not a Morse code.
static const char UNKNOWN = '#';
// Typed for "delete the previous character".
static const char BACKSPACE = '\b';

static const int8_t NO_LAYER = -1;
static const uint8_t BASE = 0;
static const uint8_t MAX_LAYERS = 2;  // base, shift
static const uint8_t MAX_KEYS = 32;

enum class Type : uint8_t {
  Inherit,  // a layer slot with no action of its own: falls back to base
  None,
  Elements,
  Commit,
  Layer,
  Modifier,
  Char,
  Space,
  Backspace,
};
enum class Scope : uint8_t { Stroke, Letter };
enum class ModMode : uint8_t { Hold, OneShot, Both };
enum class Repeat : uint8_t { None, First, Last, All };

struct Action {
  Type type;
  // Elements: '.' and '-' to append. Char: the character(s) to type.
  const char *value;
  // Elements: end the letter right after.
  bool commit;
  // Layer, Modifier: which layer.
  uint8_t layer;
  Scope scope;
  ModMode mode;
  // Commit: see types.ts. maxElements < 0 means not set.
  const Action *whenEmpty;
  const Action *whenShifted;
  int8_t maxElements;
  const Action *whenLonger;
  bool onRelease;
  Repeat repeat;
  const Action *together;
};

struct Key {
  uint8_t row, col;  // 1-based
  Action layers[MAX_LAYERS];
};

struct Layout {
  const char *id;
  uint8_t rows, cols;
  uint8_t strokesPerLetter;  // 0 = only explicit commits end a letter
  bool spaceOnEmptyCommit;   // commitOnEmpty: "space"
  uint16_t timeoutMs;        // 0 = off
  bool timeoutCancels;       // timeoutAction: "cancel" (else commit)
  uint8_t keyCount;
  const Key *keys;           // in R1C1, R1C2, ... order: the index is the key id
};

enum class Together : uint8_t { None, Armed, Done };

struct State {
  char buffer[24];  // pending elements; a repeat can double it before it commits
  uint8_t len;
  uint8_t strokes;
  uint32_t held;     // bit i: key i is down
  int8_t oneShot;    // layer armed for the next stroke
  int8_t oneShotKey; // key whose layer action armed it, while held
  bool oneShotUsed;
  int8_t letterLayer;
  uint8_t lastLayer;
  char lastStroke[8];
  char firstStroke[8];
  int8_t modAlone;
  Together together;
};

// Text typed by one event (may hold BACKSPACE).
struct Output {
  char text[24];
  uint8_t len;
  void clear() { len = 0; text[0] = 0; }
  void add(char c) {
    if (len < sizeof(text) - 1) { text[len++] = c; text[len] = 0; }
  }
};

void reset(State &s);
// A key went down or up. `key` is the key's index in layout.keys.
void step(const Layout &layout, State &s, uint8_t key, bool down, Output &out);
// The layout's timeout elapsed since the last event (call when canExpire).
void expire(const Layout &layout, State &s, Output &out);
// Whether the timeout can fire now: enabled, something pending, no key held.
bool canExpire(const Layout &layout, const State &s);
// Character for a Morse pattern like ".-", or 0.
char decode(const char *pattern);

}  // namespace kb
