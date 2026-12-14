# 1. Modes in the double-last layout

In dot-dash-double-last-1, in the firmware and in the web app.

## Spec

Pressing ⏎ or ⏎⏎ *first* in a letter, before any symbol, no longer just rolls
into the letter: it can put the keyboard in a mode, depending on the keys that
follow. ⏎ or ⏎⏎ pressed after a symbol works as before.

Modes are part of a layout, defined as data, so they are easy to add and change.
Two kinds:

- **Held**: on while the key that started it is held; ends when it comes up.
- **Persistent**: stays on until an exit key.

### Numbers (held, on ⏎⏎)

Hold ⏎⏎, tap · or – 1 to 5 times, release ⏎⏎. Release fills the letter up to 5
elements with the opposite symbol:

- `⏎⏎ · ·` = `· · – – –` = 2
- `⏎⏎ – – –` = `– – – · ·` = 8
- 5 dots is 5, 5 dashes is 0.

Rest of the numbers mode: to be specified.

### Arrows (persistent, ⏎ then ·)

Hold ⏎ and press ·. Then:

| | C1 | C2 | C3 |
|---|---|---|---|
| R1 | exit (backspace while a modifier is held) | ↑ | modifiers, by presses |
| R2 | ← | ↓ | → |

The modifier key counts presses in a row, in binary: bit 0 shift, bit 1 option,
bit 2 command. The last press is held; modifiers are on only while it is.

| Presses | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| Holds | ⇧ | ⌥ | ⇧⌥ | ⌘ | ⇧⌘ | ⌥⌘ | ⇧⌥⌘ |

Command backspace (delete to the start of the line), from letters: ⏎ + ·, then
–· –· –· –·(held) + ·–.

## Decisions

- "First in a letter": no symbol typed yet and no other key down.
- ⏎ alone is still space, ⏎⏎ alone still backspace, ⏎ and ⏎⏎ together still
  return, also while numbers mode is on.
- Lost: rolling ⏎ just *before* the only symbol of a letter (`⏎ ·` for E now
  enters arrows; `· ⏎` still types E). Rolling ⏎ before the last symbol of a
  longer letter still works.
- Each press of the modifier key must come within the layout's timeout
  (500 ms) of the last, or the count starts over. It also starts over after the
  held press is used for a key, or when another key is pressed in between.
- In numbers mode only · and – count; ·– and –· do nothing.
- More than 5 elements isn't padded and types nothing (not a number).

## Open

- The rest of the numbers mode.
- Other modes on ⏎ + a key.
