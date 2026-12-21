// Bluetooth keyboard. Every name (bt: iphone) is a keyboard of its own to the
// outside: it has its own address, so each computer or phone knows only the name it
// was paired with, and picking a name picks the device.

#pragma once
#include <stdint.h>

namespace bt {

enum class State : uint8_t {
  Off,
  Pairing,    // never paired under this name: waiting for a device to pair
  Looking,    // waiting for the paired device to connect
  Connected,
};

// Becomes the keyboard with this name. False if Bluetooth can't start.
bool start(const char *name);
// Disconnects and goes silent.
void stop();
// Call often. True when state() has changed.
bool poll();
State state();
// Sends a key press (keycode 0: all keys up). False if it has to be tried again.
bool send(uint8_t modifier, uint8_t keycode);
// Forgets the device paired under the current name and pairs again.
void forget();
// The same for any name, while Bluetooth is off.
void forget(const char *name);
// Whether a device is paired under this name.
bool isPaired(const char *name);

}  // namespace bt
