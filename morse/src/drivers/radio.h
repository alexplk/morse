#pragma once
#include <Arduino.h>
#include "link/protocol.h"

// Broadcasts messages over Bluetooth LE and listens for everyone else's.
// Each chip family has its own radio_*.cpp.

struct RadioPacket {
  uint32_t at;  // millis() when it was heard
  uint8_t len;
  uint8_t data[MSG_MAX];
};

// Start or stop listening. The radio is off until the first radioListen(true).
void radioListen(bool on);
// Keep broadcasting this message until the next one or radioStop()
void radioSend(const uint8_t *data, int len);
void radioStop();
// Next received message, false if there are none waiting
bool radioReceive(RadioPacket &p);
