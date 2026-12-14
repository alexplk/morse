# Keypad layouts R&D

Research into keypads that type Morse with several keys instead of one paddle: each letter is a short sequence (or chord) of strokes on a small grid, and the device sends it as a Bluetooth keyboard. The aim is to settle a layout here before it goes into the sketch.

## Browser app (`web/`)

```sh
cd rnd/layouts/web
npm install
npm run dev     # http://localhost:5173
npm test        # interpreter and analyzer tests
```

It is published with GitHub Pages at https://alexplk.github.io/morse/, served from the `gh-pages` branch. To update it, build with the Pages base path and push `dist/` to that branch:

```sh
npm run build:pages
git -C ../../.. worktree add /tmp/morse-pages gh-pages
rm -rf /tmp/morse-pages/* && cp -R dist/. /tmp/morse-pages/
git -C /tmp/morse-pages add -A && git -C /tmp/morse-pages commit -m "Publish layouts app" && git -C /tmp/morse-pages push
git -C ../../.. worktree remove /tmp/morse-pages
```

Two tools at the top of the sidebar, with the layouts listed below them:

- **Layouts**: pick a layout, then click the key panel and play it from your keyboard (default right hand on `U I O` / `J K L`) or with the mouse. Alt-click latches a key down, for trying chords with the mouse. The **Keys / Text** switch beside the output picks what the keyboard does: Keys plays the layout, Text types straight into the output, for a Morse keyboard that does its own decoding (the one in `keyboard/`). The choice is remembered. Key events go to a hidden text field, so on an iPhone tapping the panel takes a hardware keyboard's keys, and space doesn't scroll the page. Underneath, every down/up event is logged with how the layout read it. The cheat sheet lists the easiest gesture for each character. **Edit config** opens the layout's JSON: Apply changes it, Save as variant makes a copy. Edits are kept in the browser's localStorage only.
- **Analyzer**: picks the cheapest way to type a sample text on each layout and compares presses per character and effort per character. It also shows key and finger load and the cost of each character. The effort model's weights can be edited.

## How a layout works

A layout is plain data (`web/src/engine/types.ts`, built-ins in `web/src/layouts/builtin.ts`). Keys are addressed `r#c#`, 1-based. Each key has an action per layer:

| action | effect |
| --- | --- |
| `elements` | append dots/dashes to the letter (`commit: true` ends the letter too) |
| `commit` | end the letter; on an empty letter, do `whenEmpty` if set, else a space if `commitOnEmpty` is `space`; right after a shifted stroke, do `whenShifted` if set; with `maxElements`, a longer buffer does `whenLonger`; with `onRelease`, it acts on key-up; with `repeat` (`first`, `last` or `all`), it repeats the first stroke, the last stroke or the whole letter before committing; with `together`, two on-release commit keys pressed at once do that action instead |
| `layer` | arm a layer for the next stroke (`scope: "stroke"`) or the rest of the letter (`"letter"`) |
| `modifier` | switch layer while held (`hold`), for the next stroke after a tap (`oneshot`), or `both` |
| `char`, `space`, `backspace` | direct output |

Layout-wide settings:

- `strokesPerLetter`: auto-commit after N strokes (0 = only explicit commits).
- `timeoutMs`, `timeoutAction`: after this long with no key events and no key held, an incomplete letter is committed (or, with `cancel`, dropped) and an armed one-shot is cleared. 0 turns it off. The built-ins use 500 ms. `dot-dash-shift-1` cancels (every letter takes two strokes, a pause sends nothing); the baseline and chord demo commit, so `·` then a pause types E there.
- `resolve: "press"`: keys act on key-down, so rolled presses work naturally.
- `resolve: "chord"`: keys collect until all are released, then the ordered combination is looked up in `chords`. With `ordered: true`, inversions (same keys, different order) are different chords.

`dot-dash-shift-1` is the first idea:

```
 ·      ⏎ commit/⇧ –
 ·–     (spare)    –·          shifted: ·– → ··,  –· → ––
```

Two strokes per letter: `· ⏎` = E, `· ·` = I, `· –` = A, `– ·` = N, `–· ·` = D. Commit only finishes a single `·` or `–` (E, T); the pair keys never need it, since `· –` and `– ·` already make A and N in two strokes. Anywhere else the key shifts the next stroke: pressed first (`⏎ ·– ·` = S, `⏎ –· ·` = G, `⏎ ·– ·–` = V), after a pair key (`·– ⏎ ·` = L, `·– ⏎ –` = J, `–· ⏎ ·` = B, `–· ⏎ –` = Y) or after a shifted stroke (`⏎ · ⏎ ·` = H). Held down, it shifts every stroke until released, like a shift key (hold `⏎`, `· ·` = H). Pressed again while shifted it is a space (its shift-layer action), so `⏎ ⏎` = space. A pause cancels an unfinished letter.

`dot-dash-commit-1` has the same keys with no shift and no fixed length: a letter is any run of strokes ending in commit (`· · · · ⏎` = H, `·– · ⏎` = R). Commit has `onRelease: true`, so it acts when it comes up: it can be rolled with the last symbol, pressed just before or just after it, or held over the whole letter. Commit on an empty letter is a space, so `· ⏎ ⏎` = E and a space. A 500 ms pause cancels, but never while a key is held. `dot-dash-commit-2` is the same with the rows swapped (`·`, commit, `–` on the bottom).

`dot-dash-double-last-1` is `dot-dash-commit-2` with a double commit `⏎⏎` on the spare top middle key: it commits like `⏎` but repeats the letter's last stroke first (`· ⏎⏎` = I, `– ⏎⏎` = M, `–· ⏎⏎` = C, `· · ⏎⏎` = S). It is a `commit` with `repeat: "last"`; like commit it acts on release, rolls, and is a space on an empty letter. In both double-last layouts, `⏎⏎` on an empty letter is a backspace (its `whenEmpty`), and `⏎` and `⏎⏎` pressed together are a return (its `together` action, which fires once when the first of the two keys comes up). `dot-dash-double-last-1` also has **modes**, started by pressing `⏎⏎` or `⏎` first in a letter: hold `⏎⏎` for numbers (tap `·` or `–` 1 to 5 times, release, and the letter is filled up to 5 with the opposite: `⏎⏎ · ·` = 2), or hold `⏎`, press `·` for arrows (↑ on `⏎⏎`, ← ↓ → on the bottom row, `–·` counts presses into modifiers in binary, holding the last: 1 shift, 2 option, 3 shift option, 4 command … 7 all three; `·–` exits, or is backspace while a modifier is held). See *Modes* below. `dot-dash-double-last-2` mirrors its top row (`–·`, `⏎⏎`, `·–`). `dot-dash-double-first-1` uses `repeat: "first"`: the first stroke is repeated right after itself (`· – ⏎⏎` = `· · –` = U, `– ·– ⏎⏎` = Q). `dot-dash-double-all` is the same with `repeat: "all"`: the double commit repeats the whole letter (`· · ⏎⏎` = H, `– · ⏎⏎` = C).

In the app the commit key shows what it would do next: ⇧ shift when no letter is started, ⏎ commit partway through a letter, and pressed in yellow with "shift • space" while shifted.

## Modes

A layout's `modes` are sets of key actions that replace its own while they are on (`ModeDef` in `web/src/engine/types.ts`, the built-in ones in `web/src/layouts/builtin.ts`). A mode starts with an on-release commit key pressed first in a letter (`enter.prefix`), by itself or followed by `enter.key` while the prefix is still down. `until: "release"` ends it when the prefix comes up, and its `onRelease` action types what it collected (numbers use a commit with `pad: 5`); `until: "exit"` keeps it on until an `exit` action. Mode keys can use the usual actions and three more: `key` (an arrow, sent with the modifiers held at the time), `hold` (keyboard modifiers by the number of presses in a row, in binary over its `mods` list, on while the last press is held) and `exit`. A mode's `whenModified` replaces some keys while a modifier is held. The cheat sheet lists each mode's keys under the symbols, and the key panel shows them while a mode is on. Arrows in the output are drawn as small key chips.

## Complexity score

The cheat sheet ranks each way of typing a character with a score that starts at 100% and loses 10% per point (rules in `web/src/engine/complexity.ts`, all adjustable): 1 per press after the first two, 1 per press made while another key is held, 1 for the same key twice, 2 for a row change in the same column, 1 for a row change to another column; moving along a row costs nothing. Easy rolls cost nothing and count as one stroke: a commit that ends the gesture, rolled into the last symbol, and gap rolls, an outer-column pair in different rows (`R1C3` then `R2C1`) that skips the middle column. A roll that takes in a commit is drawn as one pill split into its keys; a gap roll on its own is drawn as separate keys (**Roll keys**), or, with the cheat sheet's **Roll chart** switch, as one key holding a small picture of the keypad with the roll's path drawn through it: a dot where it starts and an arrow head where it ends. A commit rolled between two symbols is drawn where the hand passes it (`–· · ⏎⏎` sweeps C3 → ⏎⏎ → C1). The choice is remembered. A layout can change any rule with its `scoring` field: `dot-dash-double-last-1` starts from one stroke rather than two (`freeKeys: 1`), rolls the outer columns within a row too (`– ⏎⏎ ·` = D is one motion), and charges an extra stroke 1 or its other deductions, whichever is more, not both (`extraKeyStacks: false`): `· · ⏎⏎` = S is 90%, `·– · ⏎⏎` = L is 80%. Each square is tinted from white (100%) to red (0%) by the score once that press is counted, and the final score follows the keys. Alternatives are listed simplest first.

## Effort model

`web/src/engine/effort.ts`. Each press costs its finger's base cost plus a row cost, plus:

- same key again: small cost;
- same finger, different key: large cost, plus more for each row or column it travels;
- same finger as two presses back (a skipgram): a fraction of that cost;
- different finger: small cost per row changed;
- each other key held down: hold cost. A held key blocks its finger, so a press that needs that finger is impossible.
- waiting for the timeout: wait cost (not a press; it also resets finger history, since the finger has had time to recover).

The analyzer runs the real interpreter rather than a separate encoder. For each character it searches down/up sequences for the cheapest one that types it. A Viterbi pass then chains characters, so the transition from one letter into the next is counted.

## Porting to the device

`web/src/engine/interpreter.ts` is the part that goes to C++. It is a pure `step(layout, state, event)` with a flat state struct and no clock, so it maps onto a struct and a function. The caller owns the timeout: call `expire(layout, state)` once `millis() - lastEvent >= timeoutMs`, and only when `canExpire` is true. The sequences in `interpreter.test.ts` can serve as test vectors for the port.
