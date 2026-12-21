// See engine.h. Function by function this follows interpreter.ts, so a change
// there maps onto the same place here; tests/vectors.h checks they agree.

#include "engine.h"

#include <string.h>

namespace kb {

namespace {

struct Code {
  const char *pattern;
  char ch;
};

// Same table as morse/src/code/morse_code.cpp and the web app's morse.ts.
const Code MORSE[] = {
  {".-", 'A'},     {"-...", 'B'},   {"-.-.", 'C'},   {"-..", 'D'},     {".", 'E'},
  {"..-.", 'F'},   {"--.", 'G'},    {"....", 'H'},   {"..", 'I'},      {".---", 'J'},
  {"-.-", 'K'},    {".-..", 'L'},   {"--", 'M'},     {"-.", 'N'},      {"---", 'O'},
  {".--.", 'P'},   {"--.-", 'Q'},   {".-.", 'R'},    {"...", 'S'},     {"-", 'T'},
  {"..-", 'U'},    {"...-", 'V'},   {".--", 'W'},    {"-..-", 'X'},    {"-.--", 'Y'},
  {"--..", 'Z'},
  {"-----", '0'},  {".----", '1'},  {"..---", '2'},  {"...--", '3'},   {"....-", '4'},
  {".....", '5'},  {"-....", '6'},  {"--...", '7'},  {"---..", '8'},   {"----.", '9'},
  {".-.-.-", '.'}, {"--..--", ','}, {"..--..", '?'}, {".----.", '\''}, {"-.-.--", '!'},
  {"-..-.", '/'},  {"-.--.", '('},  {"-.--.-", ')'}, {".-...", '&'},   {"---...", ':'},
  {"-.-.-.", ';'}, {"-...-", '='},  {".-.-.", '+'},  {"-....-", '-'},  {"..--.-", '_'},
  {".-..-.", '"'}, {"...-..-", '$'}, {".--.-.", '@'},
};

struct Ctx {
  const Layout &layout;
  State &s;
  int8_t key;     // key whose event is being handled, or -1
  uint8_t layer;  // layer the current stroke is taken in
  Output &out;
};

bool isHeld(const State &s, int8_t key) { return key >= 0 && (s.held >> key) & 1; }

const Action &actionFor(const Key &key, uint8_t layer) {
  const Action &a = key.layers[layer];
  return a.type == Type::Inherit ? key.layers[BASE] : a;
}

const Action *modifierOf(const Key &key) {
  return key.layers[BASE].type == Type::Modifier ? &key.layers[BASE] : nullptr;
}

const Action *releaseCommit(const Key &key) {
  const Action &a = key.layers[BASE];
  return a.type == Type::Commit && a.onRelease ? &a : nullptr;
}

bool hasPending(const State &s) {
  return s.len > 0 || s.oneShot != NO_LAYER || s.letterLayer != NO_LAYER || s.modKey >= 0;
}

const Mode *modeAt(const Layout &layout, int8_t i) { return i >= 0 && i < layout.modeCount ? &layout.modes[i] : nullptr; }

// Keyboard modifiers held now: the counted Hold key, if it is down.
uint8_t heldMods(const Layout &layout, const State &s) {
  const Mode *mode = modeAt(layout, s.mode);
  if (!mode || !isHeld(s, s.modKey)) return 0;
  const Action &a = mode->keys[s.modKey];
  if (a.type != Type::Hold) return 0;
  uint8_t bits = 0;
  for (uint8_t i = 0; i < 4; i++)
    if (s.modCount & (1 << i)) bits |= (a.modOrder >> (4 * i)) & 0x0f;
  return bits;
}

// A key's action in a mode: whenModified while a modifier is held, else keys.
const Action &modeAction(const Mode &mode, int8_t id, uint8_t mods) {
  if (mods && mode.whenModified && mode.whenModified[id].type != Type::Inherit) return mode.whenModified[id];
  return mode.keys[id];
}

bool isLetterEmpty(const State &s) { return s.len == 0 && s.oneShot == NO_LAYER && s.letterLayer == NO_LAYER; }

const Action *commitBranch(const Action &a, const State &s) {
  if (a.whenEmpty && isLetterEmpty(s)) return a.whenEmpty;
  if (a.whenShifted && s.len > 0 && s.lastLayer != BASE && s.oneShot == NO_LAYER) return a.whenShifted;
  if (a.whenLonger && a.maxElements >= 0 && s.len > a.maxElements && s.oneShot == NO_LAYER) return a.whenLonger;
  return &a;
}

// Layer from held modifiers (last one wins), ignoring one-shots.
int8_t heldLayer(const Layout &layout, uint32_t held) {
  int8_t layer = NO_LAYER;
  for (uint8_t i = 0; i < layout.keyCount; i++) {
    if (!((held >> i) & 1)) continue;
    const Action *mod = modifierOf(layout.keys[i]);
    if (mod) layer = mod->layer;
  }
  return layer;
}

void clearOneShot(State &s) {
  s.oneShot = NO_LAYER;
  s.oneShotKey = -1;
  s.oneShotUsed = false;
}

// Layer for a stroke starting now; consumes an armed one-shot unless the key that armed it is held.
uint8_t takeLayer(Ctx &ctx) {
  State &s = ctx.s;
  const int8_t held = heldLayer(ctx.layout, s.held);
  if (held != NO_LAYER) return held;
  if (s.oneShot != NO_LAYER) {
    const uint8_t layer = s.oneShot;
    if (s.oneShotKey >= 0 && isHeld(s, s.oneShotKey)) {
      s.oneShotUsed = true;
      return layer;
    }
    clearOneShot(s);
    return layer;
  }
  return s.letterLayer != NO_LAYER ? s.letterLayer : BASE;
}

void copy(char *dst, size_t size, const char *src) {
  strncpy(dst, src, size - 1);
  dst[size - 1] = 0;
}

void append(State &s, const char *elements) {
  for (const char *p = elements; *p && s.len < sizeof(s.buffer) - 1; p++) s.buffer[s.len++] = *p;
  s.buffer[s.len] = 0;
}

// The letter is over (sent or abandoned): reset everything that belongs to it.
void endLetter(State &s) {
  s.len = 0;
  s.buffer[0] = 0;
  s.strokes = 0;
  s.letterLayer = NO_LAYER;
  s.lastLayer = BASE;
  s.lastStroke[0] = 0;
  s.firstStroke[0] = 0;
}

void commit(Ctx &ctx) {
  State &s = ctx.s;
  if (s.len == 0) {
    endLetter(s);
    if (ctx.layout.spaceOnEmptyCommit) ctx.out.add(' ');
    return;
  }
  const char ch = decode(s.buffer);
  ctx.out.add(ch ? ch : UNKNOWN);
  endLetter(s);
}

void flush(Ctx &ctx) {
  if (ctx.s.len > 0) commit(ctx);
}

void apply(Ctx &ctx, const Action &action) {
  State &s = ctx.s;
  const Layout &layout = ctx.layout;
  switch (action.type) {
    case Type::Elements:
      if (s.len == 0) copy(s.firstStroke, sizeof(s.firstStroke), action.value);
      append(s, action.value);
      s.strokes++;
      s.lastLayer = ctx.layer;
      copy(s.lastStroke, sizeof(s.lastStroke), action.value);
      if (action.commit) commit(ctx);
      else if (layout.strokesPerLetter > 0 && s.strokes >= layout.strokesPerLetter) commit(ctx);
      else if (s.len >= MAX_CODE) commit(ctx);
      return;
    case Type::Commit: {
      const Action *branch = commitBranch(action, s);
      if (branch != &action) {
        apply(ctx, *branch);
        return;
      }
      if (action.pad > 0 && s.len > 0 && s.len < action.pad) {
        const char fill = s.buffer[s.len - 1] == '.' ? '-' : '.';
        while (s.len < action.pad && s.len < sizeof(s.buffer) - 1) s.buffer[s.len++] = fill;
        s.buffer[s.len] = 0;
      }
      if (action.repeat != Repeat::None && s.len > 0) {
        char again[sizeof(s.buffer)];
        copy(again, sizeof(again),
             action.repeat == Repeat::All ? s.buffer : action.repeat == Repeat::First ? s.firstStroke : s.lastStroke);
        if (action.repeat == Repeat::First) {
          char rest[sizeof(s.buffer)];
          copy(rest, sizeof(rest), s.buffer);
          s.len = 0;
          append(s, again);
          append(s, rest);
        } else {
          append(s, again);
        }
      }
      commit(ctx);
      return;
    }
    case Type::Layer:
      if (action.scope == Scope::Stroke) {
        s.oneShot = action.layer;
        s.oneShotKey = isHeld(s, ctx.key) ? ctx.key : -1;
        s.oneShotUsed = false;
      } else {
        s.letterLayer = action.layer;
      }
      return;
    case Type::Char:
      flush(ctx);
      endLetter(s);
      for (const char *p = action.value; *p; p++) ctx.out.add(*p);
      return;
    case Type::Space:
      flush(ctx);
      endLetter(s);
      ctx.out.add(' ');
      return;
    case Type::Backspace:
      if (hasPending(s)) {
        endLetter(s);
        clearOneShot(s);
      } else {
        ctx.out.add(BACKSPACE);
      }
      return;
    case Type::Key: {
      flush(ctx);
      const uint8_t bits = heldMods(layout, s);
      if (bits) ctx.out.add((char)(MOD_PREFIX | bits));
      for (const char *p = action.value; *p; p++) ctx.out.add(*p);
      return;
    }
    case Type::Exit:
      s.mode = -1;
      s.modKey = -1;
      s.modCount = 0;
      return;
    case Type::Hold:
    case Type::Modifier:
    case Type::None:
    case Type::Inherit:
      return;
  }
}

// Two on-release commit keys went down together: act once, when the first comes
// up. Returns whether it handled the release.
bool togetherUp(Ctx &ctx, const Action &action) {
  State &s = ctx.s;
  const Layout &layout = ctx.layout;
  if (s.together == Together::Armed) {
    s.together = Together::Done;
    const Action *both = action.together;
    for (uint8_t i = 0; i < layout.keyCount && !both; i++) {
      const Action *a = isHeld(s, i) ? releaseCommit(layout.keys[i]) : nullptr;
      if (a && a->together) both = a->together;
    }
    if (both) apply(ctx, *both);
    return true;
  }
  if (s.together == Together::Done) {
    bool commitHeld = false;
    for (uint8_t i = 0; i < layout.keyCount; i++)
      if (isHeld(s, i) && releaseCommit(layout.keys[i])) commitHeld = true;
    if (!commitHeld) s.together = Together::None;
    return true;
  }
  return false;
}

// An on-release commit key pressed first in a letter, nothing else down, and modes start with it.
bool startsPrefix(const Layout &layout, const State &s, int8_t id) {
  if (!isLetterEmpty(s) || s.held != (1u << id) || s.mode >= 0) return false;
  for (uint8_t i = 0; i < layout.modeCount; i++)
    if (layout.modes[i].prefix == id) return true;
  return false;
}

// A key went down while a mode is on.
void modeDown(Ctx &ctx, const Mode &mode, int8_t id) {
  State &s = ctx.s;
  const Layout &layout = ctx.layout;
  // In a held mode the other commit key still pairs with the prefix (commit and double together).
  const Action *commitKey = releaseCommit(layout.keys[id]);
  if (mode.untilRelease && commitKey && s.prefix >= 0 && id != s.prefix) {
    const Action *prefix = releaseCommit(layout.keys[s.prefix]);
    if ((commitKey->together || (prefix && prefix->together)) && s.together == Together::None)
      s.together = Together::Armed;
    return;
  }
  const Action &action = modeAction(mode, id, heldMods(layout, s));
  if (action.type == Type::Hold) {
    s.modCount = s.modKey == id ? s.modCount + 1 : 1;
    s.modKey = id;
    s.modAlone = id;
    return;
  }
  s.modAlone = -1;
  // A key pressed with the modifier key up ends the count.
  if (s.modKey >= 0 && !isHeld(s, s.modKey)) {
    s.modKey = -1;
    s.modCount = 0;
  }
  ctx.layer = BASE;
  apply(ctx, action);
}

// A key came up while a mode is on (not the prefix).
void modeUp(Ctx &ctx, const Mode &mode, int8_t id) {
  State &s = ctx.s;
  const Action *commitKey = releaseCommit(ctx.layout.keys[id]);
  if (mode.untilRelease && commitKey && togetherUp(ctx, *commitKey)) return;
  if (mode.keys[id].type != Type::Hold || s.modKey != id) return;
  if (s.modAlone != id) {
    // It held modifiers for other keys: the count starts over.
    s.modKey = -1;
    s.modCount = 0;
  }
  s.modAlone = -1;
}

// The prefix came up: end a held mode (typing what it collected), or act as its own commit.
void releasePrefix(Ctx &ctx, int8_t id) {
  State &s = ctx.s;
  const Action &action = *releaseCommit(ctx.layout.keys[id]);
  const Mode *mode = modeAt(ctx.layout, s.mode);
  const bool used = s.prefixUsed;
  s.prefix = -1;
  s.prefixUsed = false;
  const bool held = mode && mode->untilRelease;
  if (held) {
    s.mode = -1;
    s.modKey = -1;
    s.modCount = 0;
  }
  if (togetherUp(ctx, action)) return;
  if (held) {
    if (s.len > 0) {
      static const Action COMMIT{Type::Commit, nullptr,  false, BASE,         Scope::Stroke, ModMode::Hold, nullptr, nullptr,
                                 -1,           nullptr,  false, Repeat::None, nullptr,       0,             0};
      apply(ctx, mode->onRelease ? *mode->onRelease : COMMIT);
    } else if (!used) {
      apply(ctx, action);
    }
    return;
  }
  if (used) return;  // switched a persistent mode on
  apply(ctx, action);
}

}  // namespace

char decode(const char *pattern) {
  for (const Code &c : MORSE)
    if (strcmp(c.pattern, pattern) == 0) return c.ch;
  return 0;
}

const char *encode(char ch) {
  for (const Code &c : MORSE)
    if (c.ch == ch) return c.pattern;
  return nullptr;
}

uint8_t modifiers(const Layout &layout, const State &s) { return heldMods(layout, s); }

void reset(State &s) {
  memset(&s, 0, sizeof(s));
  s.oneShot = NO_LAYER;
  s.oneShotKey = -1;
  s.letterLayer = NO_LAYER;
  s.lastLayer = BASE;
  s.modAlone = -1;
  s.together = Together::None;
  s.mode = -1;
  s.prefix = -1;
  s.prefixUsed = false;
  s.modKey = -1;
  s.modCount = 0;
}

bool canExpire(const Layout &layout, const State &s) {
  return layout.timeoutMs > 0 && s.held == 0 && hasPending(s);
}

void step(const Layout &layout, State &s, uint8_t keyIndex, bool down, Output &out) {
  out.clear();
  if (keyIndex >= layout.keyCount) return;
  const Key &key = layout.keys[keyIndex];
  const int8_t id = keyIndex;
  Ctx ctx{layout, s, id, BASE, out};
  const Action *mod = modifierOf(key);

  if (down) {
    if (isHeld(s, id)) return;  // repeat
    s.held |= 1u << id;
    // The key after a prefix can switch a mode on (and does nothing else).
    if (s.prefix >= 0 && !s.prefixUsed && s.len == 0 && id != s.prefix) {
      for (uint8_t i = 0; i < layout.modeCount; i++) {
        if (layout.modes[i].prefix == s.prefix && layout.modes[i].key == id) {
          s.mode = i;
          s.prefixUsed = true;
          return;
        }
      }
    }
    if (const Mode *mode = modeAt(layout, s.mode)) {
      modeDown(ctx, *mode, id);
      return;
    }
    if (mod) {
      s.modAlone = mod->mode == ModMode::Hold ? -1 : id;
      return;
    }
    s.modAlone = -1;
    const uint8_t layer = takeLayer(ctx);
    ctx.layer = layer;
    const Action &action = actionFor(key, layer);
    if (action.type == Type::Commit && action.onRelease && startsPrefix(layout, s, id)) {
      s.prefix = id;
      s.prefixUsed = false;
      for (uint8_t i = 0; i < layout.modeCount; i++) {
        if (layout.modes[i].prefix == id && layout.modes[i].key < 0) {
          s.mode = i;
          break;
        }
      }
    } else if (action.type == Type::Commit && action.onRelease) {
      int8_t other = -1;
      for (uint8_t i = 0; i < layout.keyCount && other < 0; i++)
        if (i != id && isHeld(s, i) && releaseCommit(layout.keys[i])) other = i;
      if (other >= 0 && (action.together || releaseCommit(layout.keys[other])->together) &&
          s.together == Together::None)
        s.together = Together::Armed;
    } else {
      apply(ctx, action);
    }
    return;
  }

  if (!isHeld(s, id)) return;
  s.held &= ~(1u << id);
  if (mod) {
    if (s.modAlone == id) {
      s.modAlone = -1;
      const int8_t was = s.oneShot;
      clearOneShot(s);
      if (was != mod->layer) s.oneShot = mod->layer;
    }
  } else if (id == s.oneShotKey) {
    if (s.oneShotUsed) clearOneShot(s);
    else s.oneShotKey = -1;  // tapped: stays armed for the next stroke
  } else if (id == s.prefix) {
    releasePrefix(ctx, id);
  } else if (const Mode *mode = modeAt(layout, s.mode)) {
    modeUp(ctx, *mode, id);
  } else if (const Action *action = releaseCommit(key)) {
    if (!togetherUp(ctx, *action)) apply(ctx, *action);
  }
}

void expire(const Layout &layout, State &s, Output &out) {
  out.clear();
  if (!canExpire(layout, s)) return;
  Ctx ctx{layout, s, -1, BASE, out};
  if (s.oneShot != NO_LAYER) clearOneShot(s);
  s.modKey = -1;
  s.modCount = 0;
  if (s.len > 0) {
    if (layout.timeoutCancels) endLetter(s);
    else commit(ctx);
  } else if (s.letterLayer != NO_LAYER) {
    endLetter(s);
  }
}

}  // namespace kb
