#!/bin/sh
# Builds and runs the engine tests on this computer (no board needed).
# Regenerate vectors.h after changing the web app's interpreter:
#   (cd rnd/layouts/web && npm run vectors)
set -e
here=$(cd "$(dirname "$0")" && pwd)
src="$here/../firmware/src"
out="${TMPDIR:-/tmp}/keyboard-engine-test"
c++ -std=c++17 -Wall -Wextra -Werror -I "$src" -I "$here" \
  "$here/engine_test.cpp" "$src/engine/engine.cpp" "$src/layouts.cpp" -o "$out"
"$out"
