// Bluetooth keyboard. Every name (bt: iphone) is a keyboard of its own to the
// outside: it has its own address, so each computer or phone knows only the name it
// was paired with, and picking a name picks the device.

#pragma once
#include <stdint.h>

namespace bt {

// What the device is to the other end.
enum class Profile : uint8_t { Keyboard, Midi };

enum class State : uint8_t {
  Off,
  Pairing,    // never paired under this name: waiting for a device to pair (MIDI: to connect)
  Looking,    // waiting for the paired device to connect
  Connected,
};

// Becomes the keyboard with this name (MIDI: "name MIDI", a device of its own). False if Bluetooth can't start.
bool start(const char *name, Profile profile = Profile::Keyboard);
// Disconnects and goes silent.
void stop();
// Call often. True when state() or midiReady() has changed.
bool poll();
State state();
// Sends a key press (keycode 0: all keys up). False if it has to be tried again.
bool send(uint8_t modifier, uint8_t keycode);
// A media key (HID consumer usage), 0: let go. False if it has to be tried again.
bool sendMedia(uint16_t usage);
// MIDI: connected and listening.
bool midiReady();
void sendMidi(uint8_t status, uint8_t data1, uint8_t data2);
// Forgets the device paired under the current name and pairs again.
void forget();
// The same for any name, while Bluetooth is off.
void forget(const char *name);
// Whether a device is paired under this name.
bool isPaired(const char *name);

}  // namespace bt
