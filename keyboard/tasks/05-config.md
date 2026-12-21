# 5. Config disk

A USB disk with `config.md` on it: a list of commands, each under the key that
runs it. The OS / shell will run them. No JSON or YAML: it has to be quick to type
on this keyboard too. Format and limits: `../README.md`, Config disk.

## Done

- The disk, `config.md`, the parser, and reading it again when it is saved.
- A mistake in the file shows its line on the screen and keeps the last good config.

## Decisions

- Entries start with `/key`, not `# key`: `#` has no Morse code, so this keyboard
  can't type it. The file is still called `config.md`.
- The disk is there whenever USB is connected.
- The last good config is only kept in memory: after a restart with a mistake in
  the file there is none.

## Open

- What the commands do, macros, and the rest of the format.
- Editing the file on the device. The firmware can write it now (the `pair` app
  does), with USB disconnected meanwhile, as the computer must not have it mounted.
- Show the disk only on command (a config app), to avoid the eject warning?
