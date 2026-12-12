// Built-in layouts, ported from rnd/layouts/web/src/layouts/builtin.ts.
// Keys are listed R1C1, R1C2, R1C3, R2C1, R2C2, R2C3, so a key's index is its
// position in that order.

#pragma once
#include "engine/engine.h"

namespace kb {

static const uint8_t SHIFT = 1;

extern const Layout dotDashShift1;
extern const Layout dotDashCommit1;
extern const Layout dotDashCommit2;
extern const Layout dotDashDoubleLast1;
extern const Layout dotDashDoubleLast2;
extern const Layout dotDashDoubleFirst1;
extern const Layout dotDashDoubleAll;

extern const Layout *const LAYOUTS[];
extern const uint8_t LAYOUT_COUNT;

// The layout with this id, or nullptr.
const Layout *layoutById(const char *id);

}  // namespace kb
