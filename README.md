# Morse trainer

A one-button Morse code trainer for ESP32 boards. Key letters and they appear on the screen, with a live view of each dot and dash. Hold the key for a long press to open the menu.

To read past messages, pick Read in the menu. Tap to scroll up, hold to scroll down, and hold again at the end to go back. The last 100 messages are kept, even with the power off.

Devices in range share what they key over Bluetooth LE ([protocol](docs/protocol.md)). Each user is a letter with its own colour, set in the menu under ID. Turn Radio off in the menu to practise alone. Messages aren't encrypted, so anyone nearby can read them.

## Devices

| Device | Hardware |
|---|---|
| `genesis_mini` | Axiometa Genesis Mini: colour screen, 5x5 LED matrix, LED button, buzzer |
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

- `morse/`: the sketch, shared by every device. Behaviour settings are in `morse/constants.h`.
- `devices/<name>/device.h`: pins, screen, and which parts the device has.
- `devices/<name>/board.conf`: the board to build for.
- `docs/protocol.md`: the radio protocol.
- `tests/`: protocol tests that run without a board, `tests/run.sh`.

To add a device, copy a folder in `devices/` and edit it. A new kind of screen also needs a `morse/display_*.cpp`.

## Genesis Mini modules

Schematics, from [Axiometa](https://www.axiometa.io):

- [AX22-0034 IPS LCD 0.96](https://www.axiometa.io/cdn/shop/files/SCH_AX22-0034.pdf)
- [AX22-0028 NeoPixel Matrix 5x5](https://www.axiometa.io/cdn/shop/files/SCH_AX22-0028.pdf)
- [AX22-0050 Tactile LED Button](https://www.axiometa.io/cdn/shop/files/SCH_AX22-0050.pdf)
- [AX22-0018 Passive Buzzer](https://www.axiometa.io/cdn/shop/files/SCH_AX22-0018.pdf)
