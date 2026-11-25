# elegoo_oled: breadboard build

An ELEGOO ESP32 dev board, a 0.96" SPI OLED and one button. The screen does everything: the block cursor stands in for the LED matrix.

Runs on hardware.

## Parts

| Part | Notes |
|---|---|
| ELEGOO ESP32 dev board | 30 pins, USB-C, ESP-WROOM-32. [Amazon B0D8T53CQ5](https://www.amazon.com/dp/B0D8T53CQ5) |
| 0.96" OLED, 128x64, SPI | 7 pins, set to 4-wire SPI (R3 and R4 fitted). SSD1306 assumed |
| Tactile button | The Morse key |
| 10 kΩ resistor | Pull-up for the key. Optional, the chip's internal pull-up is on as well |

## Wiring

Everything runs at 3.3 V. Wire it with USB unplugged. All the pins are on the side of the board with 3V3, in this order along the edge.

| Board label | GPIO | Connects to |
|---|---|---|
| 3V3 | | OLED VCC |
| GND | | OLED GND |
| D15 | 15 | leave free |
| D2 | 2 | leave free: the usual pin of the onboard LED, which shows signals |
| D4 | 4 | Key |
| RX2 | 16 | OLED D0 (CLK, SCL, SCK) |
| TX2 | 17 | OLED D1 (DIN, SDA, MOSI) |
| D5 | 5 | leave free |
| D18 | 18 | OLED RES (RST) |
| D19 | 19 | OLED DC |
| D21 | 21 | OLED CS |

Go by the printed labels, on both the board and the OLED: some OLEDs swap GND and VCC. The order above is the usual 30-pin layout, not checked against this exact board.

D15, D2 and D5 are skipped because they affect how the chip boots.

### Key

```
3V3 ──[ 10k ]──┬── D4
               │
            [button]
               │
GND ───────────┘
```

On a 4-leg tactile button, use two diagonally opposite legs.

The board's BOOT button is a second key, so you can try the screen before wiring one. Don't hold it while plugging in or pressing EN, or the board starts in download mode.

## Build and upload

From the repo root:

```
./build.sh elegoo_oled upload
```

- **Upload stalls at "Connecting...":** hold BOOT until it starts writing.
- **No port appears:** use a USB-C cable that carries data. If it still doesn't show up, install the Silicon Labs CP210x driver.

## Differences from the Genesis Mini

- One colour, so a signal shows as one block (dot), two (dash) or three (command), each growing as it fills.
- An unknown code is a `?` with its colours inverted, instead of red.
- The chart hides letters that don't match, instead of greying them.
- No beeps. The LED settings drive the onboard LED.
- The footer fits 21 characters, so long mnemonics show their end with the start clipped.

## Troubleshooting

- **Blank screen:** check DC, RES and CS first, then that VCC is on 3V3.
- **Still blank, a shifted picture or a noisy edge:** the module may be an SH1106, which needs a different driver.
- **Upside down:** set `DISPLAY_ROTATION` to 2 in `device.h`.
- **Two colours:** on yellow/blue panels the top 16 rows are yellow, which is the first console line.
