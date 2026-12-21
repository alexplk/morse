#include "pairs.h"

#include <stdio.h>
#include <string.h>

namespace pairs {

enum : uint8_t { EXIT = 0, UP = 1, YES_OR_NEW = 3, DOWN = 4, NO_OR_DELETE = 5 };

// One for every letter: its first letter is the key that wakes it.
static const char *const NAMES[] = {
  "Ant",  "Bear", "Cat",  "Dog", "Elk", "Fox",   "Goat", "Hare", "Ibis", "Jay",   "Koala", "Lion",  "Mole",
  "Newt", "Owl",  "Panda", "Quail", "Rat", "Seal", "Toad", "Urchin", "Vole", "Wolf", "Xerus", "Yak", "Zebra",
};
static const uint8_t NAME_COUNT = sizeof(NAMES) / sizeof(NAMES[0]);

static char lower(char c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }
static bool same(const char *a, const char *b) {
  for (; *a && *b; a++, b++)
    if (lower(*a) != lower(*b)) return false;
  return *a == *b;
}

template <size_t N>
static void copy(char (&to)[N], const char *from) {
  strncpy(to, from, N - 1);
  to[N - 1] = 0;
}

// The device of a Bluetooth keyboard entry, or nullptr.
static const char *deviceOf(const config::Config &c, const config::Entry &e) {
  if (!e.command || !same(e.command, "keyboard")) return nullptr;
  const char *device = c.param(e, "bt");
  return device && !*device ? "keyboard" : device;  // as Shell::start names it
}

static const config::Entry *at(const config::Config &c, uint8_t index) {
  for (uint8_t i = 0; i < c.count(); i++)
    if (deviceOf(c, c.entry(i)) && index-- == 0) return &c.entry(i);
  return nullptr;
}

uint8_t count(const config::Config &c) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < c.count(); i++) n += deviceOf(c, c.entry(i)) != nullptr;
  return n;
}

uint8_t named(const config::Config &c, const char *device) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < c.count(); i++) {
    const char *d = deviceOf(c, c.entry(i));
    n += d && same(d, device);
  }
  return n;
}

void Pairs::open() { *this = Pairs(); }

// A name whose first letter no key in the config starts with.
bool Pairs::pickNew(const config::Config &c, uint32_t seed) {
  for (uint8_t n = 0; n < NAME_COUNT; n++) {
    const char *name = NAMES[(seed + n) % NAME_COUNT];
    bool free = !named(c, name);
    for (uint8_t i = 0; i < c.count() && free; i++)
      free = !c.entry(i).command || lower(c.entry(i).key[0]) != lower(name[0]);
    if (!free) continue;
    copy(device_, name);
    key_[0] = lower(name[0]);
    key_[1] = 0;
    return true;
  }
  return false;
}

Do Pairs::key(const config::Config &c, uint8_t key, bool down, uint8_t held, uint32_t seed) {
  held_ = held;
  if (down) {
    alone_ = held == 1u << key ? key : -1;
    return Do::Nothing;
  }
  if (alone_ != key) return Do::Nothing;
  alone_ = -1;
  if (failed_) {
    failed_ = nullptr;
    return Do::Nothing;
  }

  if (ask_ != Ask::No) {
    const Ask asked = ask_;
    if (key == YES_OR_NEW || key == NO_OR_DELETE || key == EXIT) ask_ = Ask::No;
    if (key != YES_OR_NEW) return Do::Nothing;
    return asked == Ask::Add ? Do::Add : Do::Delete;
  }

  const uint8_t n = count(c);
  if (selected_ >= n) selected_ = n ? n - 1 : 0;
  switch (key) {
    case EXIT: return Do::Exit;
    case UP:
      if (n) selected_ = (selected_ + n - 1) % n;
      break;
    case DOWN:
      if (n) selected_ = (selected_ + 1) % n;
      break;
    case YES_OR_NEW:
      if (pickNew(c, seed)) ask_ = Ask::Add;
      else fail("No free letter");
      break;
    case NO_OR_DELETE:
      if (const config::Entry *e = at(c, selected_)) {
        copy(key_, e->key);
        copy(device_, deviceOf(c, *e));
        ask_ = Ask::Delete;
      }
      break;
    default: break;
  }
  return Do::Nothing;
}

void Pairs::fill(View &v, const config::Config &c, bool (*paired)(const char *name)) const {
  memset(&v, 0, sizeof(v));
  v.held = held_;
  if (failed_) return copy(v.title, failed_);
  if (ask_ != Ask::No) {
    v.asking = true;
    snprintf(v.title, sizeof(v.title), "%s %s?", ask_ == Ask::Add ? "Add" : "Delete", device_);
    if (ask_ == Ask::Add) snprintf(v.detail, sizeof(v.detail), "wakes with %s", key_);
    else snprintf(v.detail, sizeof(v.detail), "/%s and its pairing", key_);
    return;
  }
  const uint8_t n = count(c);
  if (!n) return copy(v.title, "No devices");
  const uint8_t selected = selected_ < n ? selected_ : n - 1;
  const uint8_t first = selected < ROWS ? 0 : selected - ROWS + 1;
  v.more[0] = first > 0;
  v.more[1] = first + ROWS < n;
  for (; v.count < ROWS && first + v.count < n; v.count++) {
    View::Row &row = v.rows[v.count];
    const config::Entry &e = *at(c, first + v.count);
    copy(row.name, deviceOf(c, e));
    copy(row.key, e.key);
    row.paired = paired(row.name);
    row.selected = first + v.count == selected;
  }
}

}  // namespace pairs
