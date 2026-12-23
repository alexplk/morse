# keyboard

A small 6-key Morse keyboard: 2 rows × 3 columns, the layouts researched in
`rnd/layouts/`. It pairs over Bluetooth LE as a keyboard (HID), and the board
runs the layout interpreter itself, so the computer only sees typed text.

## Board

A "ProMicro NRF52840" (marked V1940 on the back): a Pro Micro–sized nRF52840
board, the kind sold as a nice!nano clone or "SuperMini". It has USB-C, a LiPo
charger (battery on B+ and B−), and pins labelled with the chip's port and pin
(`017` = P0.17, `100` = P1.00).

On this board the LED a sketch controls is the red one, on P0.15. The blue LED
belongs to the charger: with no battery connected it flickers whatever the
sketch does.

The nRF52840 does Bluetooth LE and USB, and sleeps far deeper than an ESP32.
Any of its pins can wake it from its deepest sleep (System OFF), so a key press
can turn the keyboard back on.

Pins to leave alone: `009` and `010` are NFC pins by default (they need NFC
turned off to work as GPIO); `006` and `008` are the serial TX and RX, handy
for debugging; `RST` resets the board (tapped twice to GND it usually opens the
UF2 bootloader as a USB drive). The `101`, `102` and `107` holes in the middle
and the SWD pads on the back (VDD, DIO, CLK, GND) aren't needed.

## Wiring

Each key has its own pin; the other side of every key goes to GND. The pins use
the chip's internal pull-ups, so a key reads LOW when pressed. That's 7 wires,
no diodes and no resistors. The six key pins sit next to each other on the
left edge, right below the two GND pins, so one strip of 7 pins carries the
whole keyboard. Down the strip the keys go clockwise from the top left.

| Key  | Function (dot-dash-double-last 1) | Board pin | nRF52840 pin |
|------|-----------------------------------|-----------|--------------|
| R1C1 | `·–`                              | 017       | P0.17        |
| R1C2 | `⏎⏎` double commit                | 020       | P0.20        |
| R1C3 | `–·`                              | 022       | P0.22        |
| R2C1 | `·`                               | 011       | P0.11        |
| R2C2 | `⏎` commit                        | 100       | P1.00        |
| R2C3 | `–`                               | 024       | P0.24        |
| all  | other side of each key            | GND       | –            |

### Screen, buzzer and an extra button

Laid out for hand soldering: each part goes to one run of neighbouring pins.

```
 left edge                         right edge
 B−                                B+
 006  (free)                       RAW
 008  buzzer +                     GND  screen GND
 GND  buzzer −                     RST  (skip)
 GND  all 7 buttons                VCC  screen VCC
 017  R1C1  ·–                     031  screen SCL
 020  R1C2  ⏎⏎                     029  screen SDA
 022  R1C3  –·                     002  screen RES
 024  R2C3  –                      115  screen DC
 100  R2C2  ⏎                      113  screen CS
 011  R2C1  ·                      111  screen BLK
 104  extra button                 010  (NFC, leave)
 106  (free)                       009  (NFC, leave)
```

| Part | Signal | Board pin | nRF52840 pin |
|---|---|---|---|
| Screen: 1.69" TFT, 240 × 280, rounded corners (ST7789) | GND | GND | – |
| | VCC | VCC | – |
| | SCL (SPI clock) | 031 | P0.31 |
| | SDA (SPI data) | 029 | P0.29 |
| | RES | 002 | P0.02 |
| | DC | 115 | P1.15 |
| | CS | 113 | P1.13 |
| | BLK (backlight) | 111 | P1.11 |
| Buzzer (passive) | + | 008 | P0.08 |
| | − | GND | – |
| Extra button | one side (other side to the buttons' GND) | 104 | P1.04 |

- The screen's 8 pins usually come in the order GND, VCC, SCL, SDA, RES, DC,
  CS, BLK, which is the order of the right edge from GND down (skipping RST),
  so its wires run straight across. Check the labels on your module: some
  1.69" boards order them differently.
- BLK on a pin lets the firmware dim the backlight or turn it off before
  sleeping. If the backlight is too dim driven from the pin, tie BLK to VCC.
- `VCC` on these boards is usually switched by P0.13: the firmware sets P0.13
  HIGH to power it, and can cut the screen's power before sleeping. Check with a
  multimeter that `VCC` reads 3.3 V once P0.13 is HIGH.
- The buzzer must be a passive piezo, driven with a tone (PWM) from the pin,
  through a 100 Ω resistor. A magnetic buzzer or a louder one needs a small
  transistor. P0.08 is also the board's serial RX, which isn't needed: the
  board prints over USB.
- Still free: `006` and `106`.
- Clean the board with isopropyl alcohol after soldering. Residue around `100`
  once leaked a fast signal onto it, and the commit key pressed itself
  thousands of times a second until the board was cleaned.

Why not fewer wires:

| Wiring          | Wires | Diodes | Several keys at once                                   |
|-----------------|-------|--------|--------------------------------------------------------|
| One pin per key | 7     | 0      | Any combination reads correctly                        |
| 2 × 3 matrix    | 5     | 6      | Any combination, with the diodes                       |
| Charlieplexing  | 3     | 6      | Some 2- and 3-key combinations read as an extra key    |
| 74HC165 shift register | 3 | 0 (6 pull-up resistors) | Any combination; no wake from sleep on a key press without an extra wire |

The layouts depend on keys held together: rolls, and commit and double commit
pressed at once for return. Charlieplexed keys can misread those, because two
pressed keys in a row make a path through both diodes that looks like a third
key. With pins to spare, one pin per key is the simplest and reads every
combination.

A shift register only saves pins if the board is really short of them: it
needs pull-up resistors on its inputs, and the chip only sees keys while it
polls the register, so it can't sleep until a key wakes it unless the keys also
go to a wake pin (6 diodes into one more pin, back to 4 wires). A 2 × 3 matrix
gets to 5 pins and still wakes on any key.

## Firmware

`firmware/` is a USB keyboard: it reads the six keys, runs them through the
layout interpreter and types the result on the computer. Letters come out
lowercase; a code that isn't Morse types nothing. The red LED is on while a
letter is being keyed. USB serial prints every key event and what it typed.

- `firmware/src/engine/`: the interpreter, ported from the web app
  (`rnd/layouts/web/src/engine/interpreter.ts`), function by function. It has no
  Arduino code, so it also builds on the computer for tests.
- `firmware/src/layouts.cpp`: the built-in layouts. `LAYOUT` in `firmware.ino`
  picks one (dot-dash-double-last 1).
- `tests/`: replays 3,600 random key sequences generated from the web app's
  interpreter (including mode entries) and checks the port types the same thing
  after every event.

The modes (numbers on `⏎⏎`, arrows on `⏎` then `·`; see
[tasks/01-modes.md](tasks/01-modes.md)) send arrow keys with shift or ⌘ held as
real HID key presses.

```sh
keyboard/tests/run.sh                       # engine tests, no board needed
(cd rnd/layouts/web && npm run vectors)     # regenerate them after changing the interpreter

arduino-cli compile -b adafruit:nrf52:pca10056 --output-dir build/firmware keyboard/firmware
arduino-cli upload -p /dev/cu.usbmodem* -b adafruit:nrf52:pca10056 --input-dir build/firmware keyboard/firmware
```

The upload resets the board into its bootloader by itself. On a Mac, set
System Settings → Privacy & Security → "Allow accessories to connect" to
Always while flashing: the bootloader is a different USB device from the
firmware, and if macOS holds it back for approval it gives up after about 3
seconds and restarts the firmware, so the upload fails with "Target is not in
DFU mode". A computer
keyboard layout other than US types some symbols wrong (the board sends US key
positions).

## Sleep, wake and apps

Press any five or more keys at once and the device sleeps: the screen loses power and the
chip stops until a key goes down. Any key wakes it with the screen still dark.
Type the key of an entry in `config.md` and its app starts on the last letter, no
space needed; a 3 second pause starts the word over. The red LED shows letters
being keyed.

| Command | App |
|---|---|
| `trainer` | For practising: typing only shows on the screen, nothing is sent |
| `keyboard` | USB keyboard; with `bt: name`, a Bluetooth one |
| `morse` | Morse code chart: up and down turn its three pages, exit (R1C1) goes back to sleep |
| `keyboard` with `layout: media` | Media keys: play/pause, louder, mute / previous, quieter, next |
| `midi` | A MIDI controller over USB, or Bluetooth with `bt: name` |
| `pair` | The Bluetooth devices in `config.md`: add and delete |
| `config` | Shows `config.md` as it is: up and down scroll, exit (R1C1) goes back to sleep |
| `battery` | How full the battery is; exit (R1C1) goes back to sleep |

Plugged in or reset, it starts the first app in the file. If the file has none, or
a mistake at startup, the built-in config is used so something can always wake it.

- Asleep it keeps its memory (System ON idle), so the key that wakes it already
  counts as the first stroke. System OFF would restart it and lose the first letters.
- Key combinations that mean nothing are ignored until every key is up, so too few
  keys for sleep type nothing: both commit keys with any other key, a third key
  while `⏎` and `·` are still down, and any four keys. `⏎` and `⏎⏎` alone are
  still return. Code: `src/engine/guard.*`, in front of the interpreter.
- While three or more keys are down nothing new is sent, so a combination can
  still be dropped.
- `/t` starts before `/tr` can be typed out: the screen warns that `/tr` can't be
  reached.
- `trainer` and `keyboard` share one screen. It starts with a title above the keys
  (`Trainer`, `USB-C / Keyboard`, or the Bluetooth name), which gives way to the
  text at the first key press. It comes back while there is no connection.
- Code: `src/shell` picks the app, `src/screen.cpp` switches the panel.

### Bluetooth

```
/i
keyboard
bt: iphone
```

- The first time, it waits to be paired: pick "Morse iphone" in the phone's or
  computer's Bluetooth settings. After that it reconnects by itself.
- Every `bt:` name is a separate keyboard with its own address and pairing, so a
  device only ever sees its own. Only the one whose app is running is on the air.
- To pair again: forget the keyboard on the other device, then hold `·–` (R1C1)
  for 3 seconds while the screen says "connecting...".
- **`pair` app:** up and down browse, `·` adds a device, `–` deletes the selected
  one, `·–` exits. Both ask first: `·` is yes, `–` is no. A new device gets a
  made-up name whose first letter is free as its key (`/b`, `bt: Bear`), and
  starts waiting to be paired. Deleting removes its entry from `config.md` and its
  pairing. Keys act when they come up, alone. Code: `src/shell/pairs.*`.
- The board changes `config.md` itself for this (`src/config/edit.*`, the rest of
  the file stays as typed), and leaves USB for about a second while it does: macOS
  may say the disk wasn't ejected. Save open edits first.
- Pairings are kept in the chip, not on the config disk. Code: `src/bt`.

### Media keys and MIDI

```
/e
keyboard
layout: media
bt: iPhone

/dd
midi
bt: MacBook
ch: 10
velocity: 100
R1C1: c4 e4 g4

/dc
midi
bt: MacBook
ch: 1
play: chords
key: c
scale: major
```

- Media keys sit like the arrows: `⏎⏎` and `⏎` are louder and quieter, `·` and `–`
  previous and next track, `·–` play/pause, `–·` mute. Held, they repeat.
- `midi` plays the General MIDI drum kit on channel 10: crash, open hat, ride on
  top; kick, snare, closed hat below. `R#C#: notes` changes a key: a number, or a
  name (`c4` is 60, as Logic's C3; `eb4`, `f#4` or `fs4`), and several make a chord.
  The screen shows drum names on channel 10, note names otherwise.
- `play: chords` or `play: bass` plays the scale's degrees 1 to 6 from the bottom
  left, along the bottom row then the top: in c major C, Dm, Em, F, G, Am. Chords
  are triads from c4, bass single notes from c2. `key:` (c, eb, f# ...) and
  `scale:` (major, minor) pick the scale; channel 1 unless `ch:` says.
- Over USB it is always also a MIDI device called "Morse keyboard".
- Over Bluetooth it is a device of its own, "Morse MacBook MIDI", so a computer
  that knows the keyboard doesn't take it. A Mac connects to it in Audio MIDI
  Setup → MIDI Studio → Bluetooth, an iPhone from inside the music app. Until
  then the screen says what to connect to; "connected, not listening" means
  connected but no MIDI app has it open.
- Code: `src/midi/pad.*` reads the notes, `src/bt` has both profiles.

### Battery

The chip runs straight off the battery's supply (its VDDH pin) and measures that
voltage itself, so it needs no pin. The percentage comes from a usual lithium
battery curve, so take it as rough. With USB in it is the charger's voltage: too
high while charging, and it shows a number with no battery connected at all. Code: `src/battery`.

## The typing screen

Everything typed shows on the screen. `keyboard` also sends it to the computer or
phone; `trainer` sends nothing.

- **Typing:** the last two lines of text, the dots and dashes so far, the letter
  they make, and the six keys (green while pressed).
- **Modes:** the keys show what they do in the mode, with the modifiers held.
- **Cheat sheet:** up or down in arrows mode opens it and turns its three pages;
  leaving the mode closes it. In `keyboard` the arrows are sent too.

Code: `src/trainer/trainer.*` keeps what to show, `src/trainer/draw.*` draws it,
and `src/screen.*` sends it to the panel from its own task, so reading keys never
waits for the screen. `src/trainer/sheet.h` is generated from the web app's
analyzer: run `npm run sheet` in `rnd/layouts/web` after changing the layout or
the scoring. `tests/run.sh <folder>` saves the frames as pictures.

## Config disk

Plugged into a computer, the keyboard is also a small disk called `MORSE` with
`config.md` on it. Save the file and the firmware reads it again within a second
or so of the computer writing it: the screen says `config loaded: 3`, or names
the line with a mistake and keeps the last good config. USB serial prints what it
read.

```
/t
trainer

/i
keyboard
bt: iphone
layout: layout-1
```

`/key` starts an entry, the next line is its command, and `name: value` lines are
its parameters: plain text to the end of the line, no quotes. Blank lines and
anything before the first entry are ignored. Limits: 4 KB, 64 entries, 128
parameters. An entry with only `name: value` lines (a layout, later) has no command.

- The disk is 128 KB of the chip's flash, at `0xCD000`, right below the core's own
  storage. Firmware updates leave it alone; the firmware can grow to 668 KB before
  it reaches it.
- `keyboard/config.md` in this repo is a copy of the one in use, for reference and
  versions. Nothing reads it: copy it over by hand, either way.
- Eject it before unplugging, or macOS complains. Ejected, it stays away until the
  board restarts or is plugged in again; the keyboard keeps working.
- Code: `src/config` parses the file, `src/disk/fat.*` is the little of FAT12 that
  is needed, `src/disk/disk.*` connects it to USB and the flash.

## Screen test

`screentest/` shows red, green, blue and white full screen, then a test card:
a red square outline at the very edge (its corners are hidden by the rounded
glass), a green outline with rounded corners, a label in each corner, and
`240x280` in the middle. Over USB serial it prints each step and how many
full-screen fills per second the SPI link manages.

```sh
arduino-cli compile -b adafruit:nrf52:pca10056 --output-dir build/screentest keyboard/screentest
arduino-cli upload -p /dev/cu.usbmodem* -b adafruit:nrf52:pca10056 --input-dir build/screentest keyboard/screentest
```

What to look for: the colours in the right order (red, green, blue; if red and
blue swap, the colour order is BGR), the labels the right way up, and whether
the green outline's corners are fully visible.

## Hardware test

`hwtest/` blinks the red LED twice a second, turns on `VCC`, and over USB
serial prints each button press and release (and once a second, which buttons
are held). A passive buzzer on `008` clicks on each press. It runs on the
Adafruit nRF52 core, built for the nRF52840 DK variant, whose Arduino pin
numbers are the chip's own (P0.17 is 17, P1.00 is 32):

```sh
arduino-cli config add board_manager.additional_urls https://adafruit.github.io/arduino-board-index/package_adafruit_index.json
arduino-cli core install adafruit:nrf52

arduino-cli compile -b adafruit:nrf52:pca10056 --output-dir build/hwtest keyboard/hwtest
python3 ~/Library/Arduino15/packages/adafruit/hardware/nrf52/*/tools/uf2conv/uf2conv.py \
  -f 0xADA52840 -c -o build/hwtest/hwtest.uf2 build/hwtest/hwtest.ino.hex
cp build/hwtest/hwtest.uf2 /Volumes/NICENANO/
arduino-cli monitor -p /dev/cu.usbmodem* -c baudrate=115200
```

To load something else, tap `RST` to GND twice: the `NICENANO` drive comes back.
