# 2. Screen and the trainer app

## Spec

A 1.69" rounded-corner TFT, 240 × 280, the Apple Watch-sized kind.

Software runs as "apps"; OS and app switching come later. First app, a
trainer like the web app:

- the keys as they are pressed;
- the dot-dash reading as you type;
- the text being built up;
- the full cheat sheet, like the web app's, opened for now with ↑ and ↓ in arrows mode.

## Wiring

These modules are almost always an ST7789V2 driver on SPI, with the same 8 pins
as the 0.96" ST7735 module the README planned for. It reuses those pins:

| Screen pin | Board pin | nRF52840 |
|---|---|---|
| GND | GND | – |
| VCC | VCC | – (switched by P0.13) |
| SCL | 031 | P0.31 |
| SDA | 029 | P0.29 |
| RES (RST) | 002 | P0.02 |
| DC | 115 | P1.15 |
| CS | 113 | P1.13 |
| BLK (BL) | 111 | P1.11 |

- Check the module's printed pin order: the 1.69" boards sometimes put the pins
  in a different order than the 0.96" ones.
- Power it from 3.3 V (`VCC`), not `RAW`.

## Steps

1. Wire it (you), checking the module's pin labels against the table.
2. Flash `keyboard/screentest` (README, Screen test): colours, orientation,
   rounded corners, speed.
3. Trainer app layout, then the app.

## Settled

- The trainer sends nothing; the `keyboard` app has the same screen and sends.
  Up and down in arrows mode turn the cheat sheet's pages, and in `keyboard` also
  go to the computer; with a modifier held they don't turn pages.
- Works with the wiring above: ST7789, 32 MHz SPI, colours right, inverted (IPS).
- Upright by the labels on the module's board is `setRotation(2)`. The trainer
  runs landscape, turned 90° counter-clockwise from that: `setRotation(1)`, 280 × 240.
- Glass corners: about 40 px radius; keep content inside it.
- Call `begin()` on the custom `SPIClass` before `tft.init()`: the library only
  starts the board's own SPI ports, and without it the screen stays black.

## Open

- Try the trainer on the device: text size, speed (about 60 ms from key to screen).
