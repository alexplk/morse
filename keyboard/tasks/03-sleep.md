# 3. Sleep, wake and apps

## Done

- Any five or more keys: sleep at once, screen off. Any key wakes, screen still off.
- Typing a config key starts its app on the last letter: `trainer`, `keyboard`
  (USB or Bluetooth), `morse`. How it behaves: `../README.md`, Sleep, wake and apps.

## Decisions

- Too few keys for sleep: the combination is ignored, letter in progress included.
- After plugging in or a reset it starts the first app instead of staying dark.
- Leaving the Morse chart goes to sleep, until apps can be opened from each other.
- `morse` shows plain Morse code; the trainer's cheat sheet shows which keys.
- An unknown command shows "No such app" for 4 seconds, then sleeps.

## Next: layers

- Open an app or run a macro from a layout: exit returns to the app before. They
  work like layers and belong to the layout, so every keyboard using it has them:

  ```
  /layout-alex
  base-layout: layout-1
  layer -: morse
  layer ..: type h
  layer .-.-: type ,
  ```

- `layer X` is what to press after holding commit or double first. One key per
  shortcut, eight in all: `-` is the dash key after commit, `..` the dot key after
  double, `.-` the `·–` key after commit, `.-.-` the `·–` key after double. (The
  name is the code the two keys would make, so it says which commit is held.)
- Clash to settle: holding double is numbers mode today, and commit then · is arrows.

## Open

- Current asleep on a battery, not measured. Expected: a few microamps for the
  chip, plus what the board's regulator and charger take.
