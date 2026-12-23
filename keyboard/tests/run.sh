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

# Key combinations that mean nothing.
out="${TMPDIR:-/tmp}/keyboard-guard-test"
c++ -std=c++17 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover -I "$src" \
  "$here/guard_test.cpp" "$src/engine/guard.cpp" "$src/engine/engine.cpp" "$src/layouts.cpp" -o "$out"
"$out"

# The trainer. Its font comes from the Adafruit GFX library.
# Pass a folder to save the frames it draws: keyboard/tests/run.sh /tmp/frames
gfx="${GFX_LIBRARY:-$HOME/Documents/Arduino/libraries/Adafruit_GFX_Library}"
out="${TMPDIR:-/tmp}/keyboard-trainer-test"
c++ -std=c++17 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover -I "$src" -isystem "$gfx" \
  "$here/trainer_test.cpp" "$src/trainer/trainer.cpp" "$src/trainer/draw.cpp" "$src/battery/percent.cpp" "$src/shell/reader.cpp" \
  "$src/engine/engine.cpp" "$src/layouts.cpp" -o "$out"
"$out" "$@"

# The config file and its disk.
out="${TMPDIR:-/tmp}/keyboard-config-test"
c++ -std=c++17 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover -I "$src" \
  "$here/config_test.cpp" "$src/config/config.cpp" "$src/config/edit.cpp" "$src/disk/fat.cpp" -o "$out"
"$out"

# Sleep, wake and apps.
out="${TMPDIR:-/tmp}/keyboard-shell-test"
c++ -std=c++17 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover -I "$src" \
  "$here/shell_test.cpp" "$src/shell/shell.cpp" "$src/shell/pairs.cpp" "$src/shell/reader.cpp" "$src/midi/pad.cpp" "$src/config/config.cpp" "$src/trainer/trainer.cpp" \
  "$src/engine/engine.cpp" "$src/layouts.cpp" -o "$out"
"$out"
