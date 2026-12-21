#include "guard.h"

namespace kb {

static bool meaningless(const Layout &layout, uint32_t held, const State &s) {
  uint8_t keys = 0, commits = 0;
  for (uint8_t i = 0; i < layout.keyCount; i++) {
    if (!((held >> i) & 1)) continue;
    keys++;
    if (layout.keys[i].layers[BASE].type == Type::Commit) commits++;
  }
  if (keys >= 4) return true;
  if (s.prefix >= 0 && s.prefixUsed && keys >= 3) return true;
  const Mode *mode = s.mode >= 0 ? &layout.modes[s.mode] : nullptr;
  if (mode && !mode->untilRelease) return false;  // the commit keys are something else here
  // In a held mode the other keys may be up again, but what they typed is still pending.
  return commits >= 2 && (keys > commits || (mode && s.len > 0));
}

Verdict guard(const Layout &layout, Guard &g, State &s, uint8_t key, bool down) {
  if (down) {
    if (!g.held) g.mode = s.mode;
    g.held |= 1u << key;
  } else {
    g.held &= ~(1u << key);
  }
  if (g.ignoring) {
    if (!g.held) g.ignoring = false;
    return Verdict::Ignore;
  }
  if (!down || !meaningless(layout, g.held, s)) return Verdict::Pass;
  g.ignoring = true;
  reset(s);
  s.mode = g.mode;
  return Verdict::Dropped;
}

}  // namespace kb
