# Radio protocol

How devices share keying and text. Every device broadcasts and every device listens. There is no pairing, connection or acknowledgement; each message repeats recent history, so a lost message is usually covered by the next one.

Messages are not encrypted or signed. Anyone in range can read them or send their own.

## Carrier

A message is the manufacturer data of a non-connectable Bluetooth LE advert, under company ID `0xFFFF` (reserved for testing). A legacy advert carries 31 bytes: 4 for this wrapper, leaving 27 for the message.

| Bytes | Value |
|---|---|
| 1 | length of the rest, 3 + message length |
| 1 | `0xFF`, manufacturer data |
| 2 | `0xFF 0xFF`, company ID |
| up to 27 | message |

## Message

Two-byte values are big-endian.

| Bytes | Field |
|---|---|
| 1 | `M` (`0x4D`) |
| 1 | protocol version, 1 |
| 2 | sender ID, 1 to 26, shown as A to Z |
| 2 | message ID, one higher with every message, rolls over |
| 1 | control: bit 7 key state (1 = down), bits 4–6 speed, bits 0–3 signal count |
| 1 | ID of the latest signal, rolls over |
| ceil(count / 2) | durations |
| 1 | ID of the latest character, rolls over |
| the rest | characters |

Receivers ignore a message with another first byte or version, an unknown speed, a length that doesn't fit, or a character outside the set below.

### Speed

0 extra slow, 1 slow, 2 normal, 3 fast, 4 extra fast. The unit is 480, 240, 120, 60 or 30 ms.

### Signals

A signal is a stretch of key down or key up. They alternate, so only the latest one's state is sent (bit 7). Each gets the next signal ID.

Durations are 4 bits each, newest first, high half of the byte first. An odd count leaves the last half byte 0.

- The first is how long ago the latest signal started.
- Each of the others is how long that earlier signal lasted.

They are on a log scale from 20 to 2000 ms:

```
k      = ln(2000 / 20) / 15
encode = clamp(round(ln(ms / 20) / k), 0, 15)
decode = 20 * exp(code * k)
```

| Code | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| ms | 20 | 27 | 37 | 50 | 68 | 93 | 126 | 172 | 233 | 317 | 431 | 586 | 796 | 1082 | 1471 | 2000 |

A duration over 2000 ms can't be encoded. The list stops before it, as nothing older could be placed in time. The count can be 0.

### Characters

Newest first, as many as fit: 18 with no signals, 10 with 15 signals. The set is printable ASCII (`0x20`–`0x7E`) plus:

| Byte | Meaning |
|---|---|
| `0x0A` | line break |
| `0x7F` | a letter the sender couldn't read |

Characters older than 30 s are left out. The character ID is sent even when there are no characters.

## Sending

- A message goes out at every key change, and every 100 ms in between while active, each with a new message ID and up-to-date durations. Active means within 3 s of the last key change or character.
- The message ID, signal ID and character ID start at random values at boot.
- Signals keyed in the menu are not sent. The long press that opens it is, as it can't be told apart until it ends.

## Receiving

Receivers keep state per sender ID.

**Repeats.** A message ID that isn't newer than the last one, compared as a signed 16-bit difference, is ignored.

**Sessions.** A message ID more than 600 away from the last, or 60 s of silence, starts a new session: the sender's signals are forgotten and its line is closed. That many missed messages cover more time than the characters in one message, so old text isn't shown twice. It also keeps a one-byte character ID from being ambiguous.

**Characters.** The difference between the new and last character ID, as signed 8 bits, is how many are new. They are added in order. Overlapping ones are already there and never change, so they are skipped. If more are new than the message holds, the missing ones show as one `~`.

**Signals.** The message's stretch of time replaces the same stretch of the sender's timeline. Signals are matched by ID:

- Signals already in the timeline keep their times.
- New ones are chained on from there by duration, as arrival time is uneven.
- If the chain's end can't match the age of the latest signal, the difference is taken up in a gap, never in a dot or dash.
- With no signal in common, times come from the latest signal's age.

A key-down signal never lasts longer than 2000 ms, so a lost release can't leave it on.

**Cursors** follow bit 7 of the latest message as it arrives. The timeline is kept for drawing signals later.

**Playback.** Beeps and LEDs play each sender's signals in order, from a queue:

- A signal starts as soon as it is heard and everything before it has been played. It goes on until the next one is known, so nothing is held back when no messages are lost.
- For a sender in a new session, it starts with the oldest tone that began in the last 500 ms, as the first message may have been lost.
- A lost key change makes a signal run long, and puts playback behind by that much. Signals queued up meanwhile are played at their own lengths, which the next message carries.
- While more than 40 ms behind, each signal is cut by up to 20 % to catch up. Up to 40 ms is left alone, as it evens out the radio's delay.
- A signal isn't played for less than 0.33 units (a dot or a pause), 2 units (a dash) or 20 ms, with the sender's unit. A signal of at least 1.9 units counts as a dash, allowing for rounding.
- When more than 1 s behind, a tone is skipped along with the pause before it, as many times as it takes. With nothing to skip, the pause is cut.
- Playback is back with the sender at a pause over 2000 ms, or when it runs out of queue.
- A length is what the message says. If the signal's start and end were both heard as they happened, it is the time between those, kept within the range the code stands for.

A signal still going when its end is lost can't be shortened afterwards, so it can end up over 20 % too long. A tone can't go on past 2000 ms.

**ID clash.** A message with the receiver's own sender ID is ignored, and shown as a warning for 10 s.

## Code

| File | |
|---|---|
| `morse/src/link/protocol.*` | message encoding |
| `morse/src/link/link.*` | sending and receiving rules |
| `morse/src/drivers/radio.h`, `radio_*.cpp` | the radio, per chip family |
| `tests/` | simulated devices with message loss; `tests/run.sh` |
