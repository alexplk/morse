#!/bin/bash
# Protocol tests on this computer, no board needed
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p ../build
c++ -std=c++17 -Wall -Wextra -O1 -fsanitize=undefined,bounds -fno-sanitize-recover=all -fstack-protector-all -o ../build/test_link -I ../morse/src test_link.cpp ../morse/src/link/link.cpp ../morse/src/link/protocol.cpp
../build/test_link
