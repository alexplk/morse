// Meaningless key combinations type nothing, and real ones still work.
#include <stdio.h>

#include <algorithm>
#include <string>
#include <vector>

#include "engine/guard.h"
#include "layouts.h"

static int failed = 0;
static const kb::Layout &L = kb::dotDashDoubleLast1;
enum { DOTDASH, DOUBLE, DASHDOT, DOT, COMMIT, DASH };

struct Rig {
  kb::State s;
  kb::Guard g;
  std::string typed;
  Rig() { kb::reset(s); }
  void key(int k, bool down) {
    kb::Output out;
    out.clear();
    if (kb::guard(L, g, s, k, down) == kb::Verdict::Pass) kb::step(L, s, k, down, out);
    typed += std::string(out.text, out.len);
  }
  // "+4 -4": down and up
  Rig &play(const std::vector<int> &downs, const std::vector<int> &ups) {
    for (int k : downs) key(k, true);
    for (int k : ups) key(k, false);
    return *this;
  }
};

static void check(const char *name, const std::string &got, const std::string &want) {
  if (got == want) return;
  failed++;
  printf("FAIL %s: got \"%s\", want \"%s\"\n", name, got.c_str(), want.c_str());
}

int main() {
  // Every order of pressing and releasing 3 to 6 keys.
  int combos = 0;
  for (int set = 0; set < 64; set++) {
    std::vector<int> keys;
    for (int k = 0; k < 6; k++) if (set >> k & 1) keys.push_back(k);
    const bool both = (set >> COMMIT & 1) && (set >> DOUBLE & 1);
    if (keys.size() < 3 || (keys.size() == 3 && !both)) continue;
    std::vector<int> downs = keys;
    do {
      std::vector<int> ups = keys;
      do {
        Rig r;
        r.play(downs, ups);
        combos++;
        if (!r.typed.empty() || r.s.mode != -1 || r.s.len) check("combo", r.typed + "/mode", "");
        r.play({DOT}, {DOT}).play({COMMIT}, {COMMIT});
        check("typing after a combo", r.typed, "E");
      } while (keys.size() < 5 && std::next_permutation(ups.begin(), ups.end()));
    } while (std::next_permutation(downs.begin(), downs.end()));
  }

  check("return", Rig().play({COMMIT, DOUBLE}, {COMMIT, DOUBLE}).typed, "\n");
  check("return, other way", Rig().play({DOUBLE, COMMIT}, {COMMIT, DOUBLE}).typed, "\n");
  check("rolled A", Rig().play({DOT, DASH, COMMIT}, {DOT, DASH, COMMIT}).typed, "A");
  check("rolled number", Rig().play({DOUBLE, DOT, DASH}, {DOT, DASH}).play({}, {DOUBLE}).typed, "&");
  check("number 2", Rig().play({DOUBLE, DOT}, {DOT}).play({DOT}, {DOT, DOUBLE}).typed, "2");
  check("commit after a number's dot", Rig().play({DOUBLE, DOT}, {DOT}).play({COMMIT}, {COMMIT, DOUBLE}).typed, "");
  check("commit, dot, dash", Rig().play({COMMIT, DOT, DASH}, {COMMIT, DOT, DASH}).typed, "");

  Rig arrows;
  arrows.play({COMMIT, DOT}, {DOT, COMMIT});
  check("shift and two arrows", arrows.play({DASHDOT, DOUBLE, COMMIT}, {DOUBLE, COMMIT, DASHDOT}).typed, "\x11\x03\x11\x04");
  arrows.play({DOTDASH, DOUBLE, DOT, DASH}, {DOTDASH, DOUBLE, DOT, DASH});
  if (arrows.s.mode != 1) check("still in arrows after a combo", "off", "on");

  printf("guard: %s (%d combinations)\n", failed ? "FAILED" : "all passed", combos);
  return failed ? 1 : 0;
}
