#include "bt.h"

#include <Arduino.h>
#include <InternalFileSystem.h>
#include <bluefruit.h>
#include <string.h>

using namespace Adafruit_LittleFS_Namespace;

namespace bt {

static BLEDis info;
static BLEHidAdafruit hid;
static BLEMidi midi;
static Profile profile = Profile::Keyboard;

static bool started = false;  // the radio software, once
static bool wanted = false;
static bool settled = false;  // advertising or connected as the current name
static char name[32] = "";  // what this keyboard is called and known by
static State shown = State::Off;
static volatile bool pairedNow = false;  // set by the Bluetooth task
static volatile uint16_t pairedHandle = 0;

// One small file per name holds the address of the device paired under it.
static const char FOLDER[] = "/bt";
static bool paired = false;
static ble_gap_addr_t pairedWith;

static uint32_t hash(const char *s) {
  uint32_t h = 2166136261u;
  for (; *s; s++) h = (h ^ (uint8_t)(*s >= 'A' && *s <= 'Z' ? *s - 'A' + 'a' : *s)) * 16777619u;
  return h;
}

static void fileName(char *path, size_t size, const char *of) { snprintf(path, size, "%s/%08lx", FOLDER, (unsigned long)hash(of)); }

static bool readPaired(const char *of, ble_gap_addr_t &with) {
  char path[16];
  fileName(path, sizeof(path), of);
  InternalFS.begin();
  if (!InternalFS.exists(path)) return false;
  File f(InternalFS);
  const bool ok = f.open(path, FILE_O_READ) && f.read(&with, sizeof(with)) == (int)sizeof(with);
  if (f) f.close();
  return ok;
}

static void savePaired() {
  char path[16];
  fileName(path, sizeof(path), name);
  InternalFS.mkdir(FOLDER);
  InternalFS.remove(path);
  File f(InternalFS);
  if (!f.open(path, FILE_O_WRITE)) return;
  f.write((const uint8_t *)&pairedWith, sizeof(pairedWith));
  f.close();
}

static void onPaired(uint16_t handle, uint8_t status) {
  if (status != BLE_GAP_SEC_STATUS_SUCCESS) return;
  pairedHandle = handle;
  pairedNow = true;
}

static bool begin() {
  if (started) return true;
  Bluefruit.autoConnLed(false);  // its LED pin isn't one here
  if (!Bluefruit.begin(1, 0)) return false;
  Bluefruit.setTxPower(4);
  Bluefruit.Security.setPairCompleteCallback(onPaired);
  Bluefruit.Advertising.restartOnDisconnect(false);  // poll() does it, with the right name
  info.setManufacturer("morse");
  info.setModel("Morse keyboard");
  info.begin();
  hid.begin();
  midi.begin();
  Bluefruit.setAppearance(BLE_APPEARANCE_HID_KEYBOARD);
  InternalFS.begin();
  started = true;
  return true;
}

// The chip's own address with the name mixed in.
static bool advertise() {
  ble_gap_addr_t addr;
  memset(&addr, 0, sizeof(addr));
  addr.addr_type = BLE_GAP_ADDR_TYPE_RANDOM_STATIC;
  const uint32_t id[2] = {NRF_FICR->DEVICEADDR[0] ^ hash(name), NRF_FICR->DEVICEADDR[1]};
  memcpy(addr.addr, id, 6);
  addr.addr[5] |= 0xc0;  // marks a fixed random address
  if (!Bluefruit.setAddr(&addr)) return false;

  char title[40];
  snprintf(title, sizeof(title), "Morse %s", name);
  Bluefruit.setName(title);
  Bluefruit.Advertising.clearData();
  Bluefruit.ScanResponse.clearData();
  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  if (profile == Profile::Keyboard) Bluefruit.Advertising.addAppearance(BLE_APPEARANCE_HID_KEYBOARD);
  if (profile == Profile::Midi) Bluefruit.Advertising.addService(midi);
  else Bluefruit.Advertising.addService(hid);
  Bluefruit.ScanResponse.addName();
  Bluefruit.Advertising.setInterval(32, 244);  // 20 ms, then 152.5 ms
  Bluefruit.Advertising.setFastTimeout(30);
  return Bluefruit.Advertising.start(0);
}

static void letGo() {
  if (Bluefruit.Advertising.isRunning()) Bluefruit.Advertising.stop();
  if (Bluefruit.connected()) Bluefruit.disconnect(Bluefruit.connHandle());
  settled = false;
  pairedNow = false;
}

bool start(const char *newName, Profile as) {
  if (!begin()) return false;
  letGo();
  profile = as;
  // MIDI is a device of its own, so a computer that knows the keyboard doesn't take it.
  snprintf(name, sizeof(name), as == Profile::Midi ? "%s MIDI" : "%s", newName);
  paired = readPaired(name, pairedWith);
  wanted = true;
  return true;
}

void stop() {
  wanted = false;
  if (started) letGo();
}

static bool secured() {
  BLEConnection *c = Bluefruit.connected() ? Bluefruit.Connection(Bluefruit.connHandle()) : nullptr;
  return c && c->secured();
}

State state() {
  if (!wanted) return State::Off;
  // MIDI hosts often connect without pairing.
  if (settled && (secured() || (profile == Profile::Midi && Bluefruit.connected()))) return State::Connected;
  return paired ? State::Looking : State::Pairing;
}

bool poll() {
  if (started && wanted) {
    const bool connected = Bluefruit.connected();
    if (!settled) {
      if (!connected) settled = advertise();  // the last connection has closed
    } else if (!connected && !Bluefruit.Advertising.isRunning()) {
      settled = false;
    }
    if (pairedNow && settled) {
      pairedNow = false;
      if (BLEConnection *c = Bluefruit.Connection(pairedHandle)) {
        pairedWith = c->getPeerAddr();
        paired = true;
        savePaired();
      }
    }
  }
  // A MIDI app starts listening a little after connecting.
  const State now = state();
  const bool listening = midiReady();
  static bool wasListening = false;
  if (now == shown && listening == wasListening) return false;
  shown = now;
  wasListening = listening;
  return true;
}

bool send(uint8_t modifier, uint8_t keycode) {
  if (state() != State::Connected) return false;
  uint8_t keys[6] = {keycode, 0, 0, 0, 0, 0};
  return hid.keyboardReport(Bluefruit.connHandle(), modifier, keys);
}

bool sendMedia(uint16_t usage) {
  if (state() != State::Connected) return false;
  return usage ? hid.consumerKeyPress(Bluefruit.connHandle(), usage) : hid.consumerKeyRelease(Bluefruit.connHandle());
}

bool midiReady() { return state() == State::Connected && midi.notifyEnabled(); }

void sendMidi(uint8_t status, uint8_t data1, uint8_t data2) {
  if (!midiReady()) return;
  uint8_t message[3] = {status, data1, data2};
  midi.send(message, sizeof(message));
}

void forget() {
  if (!started || !wanted) return;
  letGo();
  forget(name);
  paired = false;
}

void forget(const char *of) {
  ble_gap_addr_t with;
  if (!readPaired(of, with)) return;
  bond_remove_key(BLE_GAP_ROLE_PERIPH, &with);
  char path[16];
  fileName(path, sizeof(path), of);
  InternalFS.remove(path);
}

bool isPaired(const char *of) {
  ble_gap_addr_t with;
  return readPaired(of, with);
}

}  // namespace bt
