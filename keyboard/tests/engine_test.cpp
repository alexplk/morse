// Replays vectors.h (generated from the web app's interpreter) through the C++
// engine and checks every event types the same text. Run: keyboard/tests/run.sh
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

#include "engine/engine.h"
#include "layouts.h"
#include "vectors.h"

static std::string escape(const std::string &s) {
  std::string r;
  for (char c : s) {
    if (c == '\n') r += "\\n";
    else if (c == '\b') r += "\\b";
    else r += c;
  }
  return r;
}

int main() {
  int failed = 0, passed = 0;
  for (const Vector &v : VECTORS) {
    const kb::Layout *layout = kb::layoutById(v.layout);
    if (!layout) {
      printf("no layout %s\n", v.layout);
      return 1;
    }
    kb::State s;
    kb::reset(s);
    kb::Output out;
    std::string got;
    const char *p = v.events;
    bool first = true;
    while (*p) {
      while (*p == ' ') p++;
      if (!*p) break;
      if (*p == 'w') {
        kb::expire(*layout, s, out);
        p++;
      } else {
        const bool down = *p == 'd';
        char *end;
        const long key = strtol(p + 1, &end, 10);
        kb::step(*layout, s, (uint8_t)key, down, out);
        p = end;
      }
      if (!first) got += '|';
      got += std::string(out.text, out.len);
      first = false;
    }
    if (got == v.outs) {
      passed++;
    } else if (failed++ < 10) {
      printf("FAIL %s\n  events: %s\n  want:   %s\n  got:    %s\n", v.layout, v.events, escape(v.outs).c_str(),
             escape(got).c_str());
    }
  }
  printf("%d passed, %d failed\n", passed, failed);
  return failed ? 1 : 0;
}
