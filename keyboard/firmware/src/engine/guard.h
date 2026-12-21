// Ignores key combinations that mean nothing, such as a hand put down to sleep
// the device with too few keys. Sits in front of step(); not in the web app.
#pragma once
#include "engine.h"

namespace kb {

struct Guard {
  uint32_t held = 0;      // keys really down
  bool ignoring = false;  // until every key is up
  int8_t mode = -1;       // the mode on before the first of these keys went down
};

enum class Verdict : uint8_t {
  Pass,     // give the event to step()
  Dropped,  // this key made it a meaningless combination: the state was reset
  Ignore,   // still part of one
};

// Call for every key event, before step(). Meaningless:
// - both commit keys with any other key (the two alone are return)
// - a third key while the two that switch a mode on are still down
// - four keys or more
Verdict guard(const Layout &layout, Guard &g, State &s, uint8_t key, bool down);

}  // namespace kb
