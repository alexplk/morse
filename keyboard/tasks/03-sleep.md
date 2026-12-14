# 3. Sleep and wake

## Spec

- Pressing all keys at once puts the device in deep sleep.
- A battery goes on B+ / B−.
- Any key wakes it.
- Later: wake straight into an app by keying a letter on wake, e.g. `– – ⏎`
  (M) for the Mac keyboard.

## Notes

- The nRF52840's deepest sleep (System OFF) wakes on a pin change, so a key
  press can wake it. It restarts the firmware on wake.
- Before sleeping: screen backlight and `VCC` (P0.13) off, LED off.

## Open

- How a wake letter is read: the key that woke the chip restarts it, so the
  letter has to be keyed after boot, or the waking key counted as its first
  stroke.
- Which letters go to which apps.
