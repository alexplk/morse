# Morse trainer

A Morse code trainer for ESP32 boards, with one key or two. Key letters and they appear on the screen, with a live view of each dot and dash. Hold the key for a long press to open the menu.

To read past messages, pick Read in the menu. The last 100 messages are kept, even with the power off.

## Controls

| | One key | Two keys |
|---|---|---|
| Main screen | Key Morse; a long press opens the menu | Primary keys Morse; secondary, both together or a long primary press opens the menu |
| Menu | Dot moves down, dash up, long press selects | Primary moves down, secondary up; both together or a long primary press selects; a long secondary press goes back |
| Read | Tap scrolls up, hold scrolls down; hold at the end to go back | Primary scrolls down (hold to keep going), secondary up; both together or a long secondary press goes back |

Devices in range share what they key over Bluetooth LE ([protocol](docs/protocol.md)). Each user is a letter with its own colour, set in the menu under ID. Turn Radio off in the menu to practise alone. Messages aren't encrypted, so anyone nearby can read them.

## Devices

| Device | Hardware |
|---|---|
| `genesis_mini` | Axiometa Genesis Mini: colour screen, 5x5 LED matrix, two-pad key or LED button, buzzer |
| `elegoo_oled` | ELEGOO ESP32 dev board on a breadboard: OLED and a button ([build notes](devices/elegoo_oled/README.md)) |

## Build and upload

Needs [arduino-cli](https://arduino.github.io/arduino-cli/) with the `esp32:esp32` core, and the Adafruit GFX, SSD1306, ST7735 and NeoPixel libraries.

```
./build.sh genesis_mini            # compile
./build.sh genesis_mini upload     # compile and upload
./build.sh genesis_mini monitor    # serial output
./build.sh genesis_mini remember   # tie the device to the board that's plugged in
```

With one board plugged in, the script finds its port. `remember` saves the board's USB serial number in an untracked `local.conf`, so the script picks the right one when several are connected. You can also give a port: `./build.sh elegoo_oled upload /dev/cu.usbserial-0001`.

## Layout

- `morse/`: the sketch, shared by every device. Behaviour settings are in `morse/src/config/constants.h`.
  - `src/drivers/`: one per kind of part (screen, matrix, keys, buzzer, LEDs, radio, flash).
  - `src/input/`: gestures from the keys (down, up, click, long, both), and the control schemes that say what they do on each screen.
  - `src/code/`, `src/link/`, `src/ui/`: Morse code, the radio protocol, and the screens.
- `devices/<name>/device.h`: which parts the device has and their pins, its keys, and its control scheme.
- `devices/<name>/board.conf`: the board to build for.
- `docs/protocol.md`: the radio protocol.
- `tests/`: protocol tests that run without a board, `tests/run.sh`.
- `rnd/layouts/`: research into multi-key keypad layouts, with a browser app to try and compare them (`rnd/layouts/README.md`).

To add a device, copy a folder in `devices/` and edit it. List its keys in `KEYS`, each as the primary or secondary key, and set `CONTROLS_TWO_KEYS` to match. A new kind of screen also needs a `morse/src/drivers/display_*.cpp`, and a new control scheme a `morse/src/input/controls_*.cpp`.

## Genesis Mini modules

Schematics, from [Axiometa](https://www.axiometa.io):

- [AX22-0034 IPS LCD 0.96](https://www.axiometa.io/cdn/shop/files/SCH_AX22-0034.pdf)
- [AX22-0028 NeoPixel Matrix 5x5](https://www.axiometa.io/cdn/shop/files/SCH_AX22-0028.pdf)
- [AX22-0017 Two Pad](https://www.axiometa.io/cdn/shop/files/SCH_AX22-0017.pdf), the keys: B1 primary, B2 secondary
- [AX22-0050 Tactile LED Button](https://www.axiometa.io/cdn/shop/files/SCH_AX22-0050.pdf), the key before; set `KEY_MODULE_TWO_PAD` to 0 in `device.h` to use it
- [AX22-0018 Passive Buzzer](https://www.axiometa.io/cdn/shop/files/SCH_AX22-0018.pdf)
