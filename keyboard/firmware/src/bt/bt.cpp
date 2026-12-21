#include "bt.h"

#include <Arduino.h>
#include <InternalFileSystem.h>
#include <bluefruit.h>
#include <string.h>

using namespace Adafruit_LittleFS_Namespace;

namespace bt {

static BLEDis info;
static BLEHidAdafruit hid;

static bool started = false;  // the radio software, once
static bool wanted = false;
static bool settled = false;  // advertising or connected as the current name
static char name[24] = "";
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

  char title[32];
  snprintf(title, sizeof(title), "Morse %s", name);
  Bluefruit.setName(title);
  Bluefruit.Advertising.clearData();
  Bluefruit.ScanResponse.clearData();
  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  Bluefruit.Advertising.addAppearance(BLE_APPEARANCE_HID_KEYBOARD);
  Bluefruit.Advertising.addService(hid);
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

bool start(const char *newName) {
  if (!begin()) return false;
  letGo();
  strncpy(name, newName, sizeof(name) - 1);
  name[sizeof(name) - 1] = 0;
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
  if (settled && secured()) return State::Connected;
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
  const State now = state();
  if (now == shown) return false;
  shown = now;
  return true;
}

bool send(uint8_t modifier, uint8_t keycode) {
  if (state() != State::Connected) return false;
  uint8_t keys[6] = {keycode, 0, 0, 0, 0, 0};
  return hid.keyboardReport(Bluefruit.connHandle(), modifier, keys);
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
