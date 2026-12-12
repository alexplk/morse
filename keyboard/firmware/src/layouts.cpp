#include "layouts.h"

#include <string.h>

namespace kb {

namespace {

constexpr Action make(Type type, const char *value = nullptr, uint8_t layer = BASE, Scope scope = Scope::Stroke) {
  return Action{type,    value,   false, layer, scope, ModMode::Hold, nullptr, nullptr, -1, nullptr, false,
                Repeat::None, nullptr};
}

constexpr Action el(const char *value) { return make(Type::Elements, value); }

constexpr Action commitAction(const Action *whenEmpty = nullptr, int8_t maxElements = -1, const Action *whenLonger = nullptr,
                              bool onRelease = false, Repeat repeat = Repeat::None, const Action *together = nullptr) {
  return Action{Type::Commit, nullptr, false, BASE,       Scope::Stroke, ModMode::Hold, whenEmpty,
                nullptr,      maxElements, whenLonger, onRelease,  repeat,        together};
}

constexpr Action INHERIT = make(Type::Inherit);
constexpr Action NONE = make(Type::None);
constexpr Action SPACE = make(Type::Space);
constexpr Action BACKSPACE_ACTION = make(Type::Backspace);
constexpr Action RETURN = make(Type::Char, "\n");
constexpr Action SHIFT_NEXT = make(Type::Layer, nullptr, SHIFT, Scope::Stroke);

// Commit only after a single · or –; anywhere else it shifts the next stroke.
constexpr Action COMMIT_SHIFT = commitAction(&SHIFT_NEXT, 1, &SHIFT_NEXT);
constexpr Action COMMIT_ON_RELEASE = commitAction(nullptr, -1, nullptr, true);
// Repeats the last stroke and commits; backspace on an empty letter; return with commit.
constexpr Action DOUBLE_LAST = commitAction(&BACKSPACE_ACTION, -1, nullptr, true, Repeat::Last, &RETURN);
constexpr Action DOUBLE_FIRST = commitAction(nullptr, -1, nullptr, true, Repeat::First);
constexpr Action DOUBLE_ALL = commitAction(nullptr, -1, nullptr, true, Repeat::All);

constexpr Key key(uint8_t row, uint8_t col, Action base, Action shift = INHERIT) { return Key{row, col, {base, shift}}; }

// dot-dash-shift 1
constexpr Key SHIFT1_KEYS[] = {
  key(1, 1, el("."), el("..")), key(1, 2, COMMIT_SHIFT, SPACE), key(1, 3, el("-"), el("--")),
  key(2, 1, el(".-"), el("..")), key(2, 2, NONE),               key(2, 3, el("-."), el("--")),
};

// dot-dash-commit 1 and 2 (rows swapped)
constexpr Key COMMIT1_KEYS[] = {
  key(1, 1, el(".")),  key(1, 2, COMMIT_ON_RELEASE), key(1, 3, el("-")),
  key(2, 1, el(".-")), key(2, 2, NONE),              key(2, 3, el("-.")),
};
constexpr Key COMMIT2_KEYS[] = {
  key(1, 1, el(".-")), key(1, 2, NONE),              key(1, 3, el("-.")),
  key(2, 1, el(".")),  key(2, 2, COMMIT_ON_RELEASE), key(2, 3, el("-")),
};

// dot-dash-double: commit 2 with a double commit on R1C2
constexpr Key DOUBLE_LAST1_KEYS[] = {
  key(1, 1, el(".-")), key(1, 2, DOUBLE_LAST),       key(1, 3, el("-.")),
  key(2, 1, el(".")),  key(2, 2, COMMIT_ON_RELEASE), key(2, 3, el("-")),
};
constexpr Key DOUBLE_LAST2_KEYS[] = {
  key(1, 1, el("-.")), key(1, 2, DOUBLE_LAST),       key(1, 3, el(".-")),
  key(2, 1, el(".")),  key(2, 2, COMMIT_ON_RELEASE), key(2, 3, el("-")),
};
constexpr Key DOUBLE_FIRST1_KEYS[] = {
  key(1, 1, el(".-")), key(1, 2, DOUBLE_FIRST),      key(1, 3, el("-.")),
  key(2, 1, el(".")),  key(2, 2, COMMIT_ON_RELEASE), key(2, 3, el("-")),
};
constexpr Key DOUBLE_ALL_KEYS[] = {
  key(1, 1, el(".-")), key(1, 2, DOUBLE_ALL),        key(1, 3, el("-.")),
  key(2, 1, el(".")),  key(2, 2, COMMIT_ON_RELEASE), key(2, 3, el("-")),
};

// All of these: 2 × 3, a commit on an empty letter types a space, and a 500 ms
// pause cancels an incomplete letter.
constexpr Layout layout(const char *id, uint8_t strokesPerLetter, const Key *keys) {
  return Layout{id, 2, 3, strokesPerLetter, true, 500, true, 6, keys};
}

}  // namespace

const Layout dotDashShift1 = layout("dot-dash-shift-1", 2, SHIFT1_KEYS);
const Layout dotDashCommit1 = layout("dot-dash-commit-1", 0, COMMIT1_KEYS);
const Layout dotDashCommit2 = layout("dot-dash-commit-2", 0, COMMIT2_KEYS);
const Layout dotDashDoubleLast1 = layout("dot-dash-double-last-1", 0, DOUBLE_LAST1_KEYS);
const Layout dotDashDoubleLast2 = layout("dot-dash-double-last-2", 0, DOUBLE_LAST2_KEYS);
const Layout dotDashDoubleFirst1 = layout("dot-dash-double-first-1", 0, DOUBLE_FIRST1_KEYS);
const Layout dotDashDoubleAll = layout("dot-dash-double-all", 0, DOUBLE_ALL_KEYS);

const Layout *const LAYOUTS[] = {
  &dotDashShift1,      &dotDashCommit1,      &dotDashCommit2,   &dotDashDoubleLast1,
  &dotDashDoubleLast2, &dotDashDoubleFirst1, &dotDashDoubleAll,
};
const uint8_t LAYOUT_COUNT = sizeof(LAYOUTS) / sizeof(LAYOUTS[0]);

const Layout *layoutById(const char *id) {
  for (const Layout *l : LAYOUTS)
    if (strcmp(l->id, id) == 0) return l;
  return nullptr;
}

}  // namespace kb
