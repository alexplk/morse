# 4. Bluetooth devices

## Spec

- A config entry with `bt: iphone` types on the device paired under that name.
  Not paired yet: go into pairing mode.
- Switching devices: put the keyboard to sleep, then type another entry's key
  (see [3. Sleep, wake and apps](03-sleep.md)).

## Done

- Built, with pairing, reconnecting and pairing again. How it behaves:
  `../README.md`, Bluetooth. Seen on the
  board: waking with `i` reconnects to an already paired device.

- `pair` app: lists the devices in the config, adds and deletes. Tried on the board.

## Decisions

- Each name gets its own Bluetooth address, so devices don't take each other's
  connection.
- With a Bluetooth app running, keys don't go to USB, even plugged in.

## To try

- Typing on the phone, modes included.
- Two devices, switching between them.
- Pairing again after the phone forgot the keyboard.
