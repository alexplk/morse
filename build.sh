#!/bin/bash
# Build, upload and monitor the sketch for one device. See README.md.
set -euo pipefail
cd "$(dirname "$0")"
ROOT=$PWD
SKETCH=morse

usage() {
  echo "Usage: ./build.sh <device> [compile|upload|monitor|remember|intellisense] [port]"
  echo "Devices: $(ls devices | tr '\n' ' ')"
  exit 1
}

DEVICE=${1:-}
ACTION=${2:-compile}
PORT=${3:-}
[ -n "$DEVICE" ] && [ -f "devices/$DEVICE/board.conf" ] || usage

FQBN=
SERIAL=
. "devices/$DEVICE/board.conf"
LOCAL=devices/$DEVICE/local.conf
if [ -f "$LOCAL" ]; then . "$LOCAL"; fi
BUILD=$ROOT/build/$DEVICE

# "port serial-number" for each USB serial port
usb_ports() {
  arduino-cli board list --json | python3 -c '
import json, sys
for d in json.load(sys.stdin).get("detected_ports") or []:
    p = d["port"]
    props = p.get("properties") or {}
    if p.get("protocol") == "serial" and "vid" in props:
        print(p["address"], props.get("serialNumber") or "-")'
}

# Serial numbers remembered for the other devices
other_serials() {
  for f in devices/*/local.conf; do
    if [ -f "$f" ] && [ "$f" != "$LOCAL" ]; then sed -n 's/^SERIAL=//p' "$f"; fi
  done
}

find_port() {
  [ -z "$PORT" ] || return 0
  local all found others
  all=$(usb_ports)
  if [ -n "$SERIAL" ]; then
    PORT=$(echo "$all" | awk -v s="$SERIAL" '$2 == s {print $1; exit}')
    if [ -z "$PORT" ]; then
      echo "The board remembered for $DEVICE isn't plugged in (or pass a port). USB ports:" >&2
      echo "${all:-none}" >&2
      exit 1
    fi
  else
    others=$(other_serials | tr '\n' ' ')
    found=$(echo "$all" | awk -v o="$others" 'BEGIN {n = split(o, a, " "); for (i = 1; i <= n; i++) skip[a[i]] = 1} NF && !($2 in skip) {print $1}')
    if [ "$(echo "$found" | grep -c .)" != 1 ]; then
      echo "Expected one free USB board for $DEVICE. Plug in just that one, or pass a port. USB ports:" >&2
      echo "${all:-none}" >&2
      exit 1
    fi
    PORT=$found
  fi
  echo "$DEVICE on $PORT"
}

compile() {
  arduino-cli compile -b "$FQBN" --build-path "$BUILD" \
    --build-property "compiler.cpp.extra_flags=\"-I$ROOT/devices/$DEVICE\" \"-I$ROOT/$SKETCH/src\"" "$@" "$SKETCH"
}

case $ACTION in
  compile) compile ;;
  upload)
    find_port
    compile
    arduino-cli upload -b "$FQBN" --build-path "$BUILD" -p "$PORT" "$SKETCH"
    ;;
  monitor)
    find_port
    arduino-cli monitor -p "$PORT" -c baudrate=115200
    ;;
  remember)
    SERIAL=  # look for an unclaimed board even if one was remembered before
    find_port
    s=$(usb_ports | awk -v p="$PORT" '$1 == p {print $2}')
    if [ -z "$s" ] || [ "$s" = "-" ]; then
      echo "$PORT has no serial number to remember" >&2
      exit 1
    fi
    echo "SERIAL=$s" > "$LOCAL"
    echo "Remembered this board for $DEVICE"
    ;;
  intellisense)
    compile --only-compilation-database
    cp "$BUILD/compile_commands.json" build/compile_commands.json
    ;;
  *) usage ;;
esac
