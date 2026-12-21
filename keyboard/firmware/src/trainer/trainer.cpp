#include "trainer.h"

#include <string.h>

namespace trainer {

void Trainer::reset() {
  memset(&view_, 0, sizeof(view_));
  view_.mode = -1;
  view_.page = -1;
  lastPage_ = 0;
}

void Trainer::notice(const char *text) {
  strncpy(view_.notice, text, sizeof(view_.notice) - 1);
  view_.notice[sizeof(view_.notice) - 1] = 0;
}

void Trainer::update(const kb::State &state, const kb::Output &out) {
  View &v = view_;
  if ((uint8_t)state.held != v.held) v.notice[0] = 0;
  v.held = (uint8_t)state.held;
  v.mode = state.mode;
  v.mods = kb::modifiers(layout_, state);

  uint8_t mods = 0;
  for (uint8_t i = 0; i < out.len; i++) {
    const char c = out.text[i];
    if ((uint8_t)c > kb::MOD_PREFIX && (uint8_t)c <= (kb::MOD_PREFIX | 0x0f)) {
      mods = c & 0x0f;
      continue;
    }
    type(c, mods);
    mods = 0;
  }
  if (v.mode < 0) v.page = -1;  // leaving arrows mode closes the cheat sheet

  if (state.len == 0) {
    if (!v.done) {  // cancelled, or nothing keyed
      v.elements[0] = 0;
      v.keyed = 0;
      v.letter = 0;
    }
    return;
  }

  // The letter in progress, as it would come out if the keys were released now.
  v.done = false;
  const size_t room = sizeof(v.elements) - 1;
  strncpy(v.elements, state.buffer, room);
  v.elements[room] = 0;
  size_t len = strlen(v.elements);
  v.keyed = (uint8_t)len;
  const kb::Mode *mode = v.mode >= 0 ? &layout_.modes[v.mode] : nullptr;
  if (mode && mode->onRelease && mode->onRelease->pad) {
    const char fill = v.elements[len - 1] == '.' ? '-' : '.';
    while (len < mode->onRelease->pad && len < room) v.elements[len++] = fill;
  } else if (!mode) {
    // A double commit held down: it repeats the last stroke when it comes up.
    for (uint8_t k = 0; k < layout_.keyCount; k++) {
      const kb::Action &a = layout_.keys[k].layers[kb::BASE];
      if (!((state.held >> k) & 1) || a.type != kb::Type::Commit || a.repeat != kb::Repeat::Last) continue;
      for (const char *s = state.lastStroke; *s && len < room; s++) v.elements[len++] = *s;
      v.keyed = (uint8_t)len;
    }
  }
  v.elements[len] = 0;
  v.letter = kb::decode(v.elements);
}

void Trainer::type(char c, uint8_t mods) {
  View &v = view_;
  if ((c == kb::KEY_UP || c == kb::KEY_DOWN) && !mods) {
    if (v.page < 0) v.page = lastPage_;
    else v.page = (v.page + (c == kb::KEY_DOWN ? 1 : SHEET_PAGES - 1)) % SHEET_PAGES;
    lastPage_ = v.page;
    return;
  }
  const bool line = mods & kb::MOD_CMD, word = mods & kb::MOD_ALT;
  const uint8_t len = (uint8_t)strlen(v.text);
  switch (c) {
    case kb::KEY_LEFT:
      v.cursor = line ? lineStart() : word ? wordStart() : v.cursor ? v.cursor - 1 : 0;
      return;
    case kb::KEY_RIGHT:
      v.cursor = line ? lineEnd() : word ? wordEnd() : v.cursor < len ? v.cursor + 1 : len;
      return;
    case kb::KEY_UP:
      if (line) v.cursor = 0;
      return;
    case kb::KEY_DOWN:
      if (line) v.cursor = len;
      return;
    case kb::BACKSPACE: {
      const uint8_t end = v.cursor;
      const uint8_t one = end ? end - 1 : 0;
      uint8_t from = line ? lineStart() : word ? wordStart() : one;
      if (from == end) from = one;  // at the start of a line it joins it to the one before
      erase(from, end);
      break;
    }
    case kb::UNKNOWN:  // the keyboard types nothing for it
      break;
    default:
      if (c != '\n' && (c < ' ' || c > '~')) return;
      insert(c);
  }
  const char *code = kb::encode(c);
  strcpy(v.elements, code ? code : "");
  v.keyed = (uint8_t)strlen(v.elements);
  v.letter = code ? c : 0;
  v.done = code != nullptr;
}

void Trainer::insert(char c) {
  View &v = view_;
  uint8_t len = (uint8_t)strlen(v.text);
  if (len == TEXT_MAX) {  // full: forget the oldest part
    const uint8_t cut = TEXT_MAX / 3;
    memmove(v.text, v.text + cut, len - cut + 1);
    len -= cut;
    v.cursor = v.cursor > cut ? v.cursor - cut : 0;
  }
  memmove(v.text + v.cursor + 1, v.text + v.cursor, len - v.cursor + 1);
  v.text[v.cursor++] = c;
}

void Trainer::erase(uint8_t from, uint8_t to) {
  View &v = view_;
  memmove(v.text + from, v.text + to, strlen(v.text) - to + 1);
  v.cursor = from;
}

uint8_t Trainer::lineStart() const {
  uint8_t i = view_.cursor;
  while (i > 0 && view_.text[i - 1] != '\n') i--;
  return i;
}

uint8_t Trainer::lineEnd() const {
  uint8_t i = view_.cursor;
  while (view_.text[i] && view_.text[i] != '\n') i++;
  return i;
}

static bool isGap(char c) { return c == ' ' || c == '\n'; }

uint8_t Trainer::wordStart() const {
  uint8_t i = view_.cursor;
  while (i > 0 && isGap(view_.text[i - 1])) i--;
  while (i > 0 && !isGap(view_.text[i - 1])) i--;
  return i;
}

uint8_t Trainer::wordEnd() const {
  uint8_t i = view_.cursor;
  while (view_.text[i] && isGap(view_.text[i])) i++;
  while (view_.text[i] && !isGap(view_.text[i])) i++;
  return i;
}

}  // namespace trainer
