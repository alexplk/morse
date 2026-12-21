// Morse keyboard firmware: a USB keyboard with a trainer on its screen.
//
// Six keys are read, run through the layout interpreter (src/engine, ported
// from the web app), and whatever it types is sent to the computer as key
// presses. The screen shows the keys, the letter being keyed and the text
// (src/trainer), with or without a computer. USB serial prints each key event
// and what it typed, for debugging. It is also a USB disk with config.md on it,
// read again whenever it is saved (src/disk, src/config).
//
// Board: ProMicro nRF52840 (nice!nano clone). Built with the Adafruit nRF52
// core for the nRF52840 DK (pca10056) variant, whose Arduino pin numbers are
// the chip's own: P0.17 is 17, P1.00 is 32. See ../README.md.

#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Adafruit_TinyUSB.h>
#include <SPI.h>

#include "src/config/config.h"
#include "src/config/default_config.h"
#include "src/disk/disk.h"
#include "src/disk/fat.h"
#include "src/engine/engine.h"
#include "src/layouts.h"
#include "src/screen.h"
#include "src/trainer/trainer.h"

// The layout to type with: one of the layouts in src/layouts.cpp.
static const kb::Layout &LAYOUT = kb::dotDashDoubleLast1;

static constexpr uint8_t P0(uint8_t n) { return n; }
static constexpr uint8_t P1(uint8_t n) { return 32 + n; }

// Key pins in layout key order: R1C1, R1C2, R1C3, R2C1, R2C2, R2C3.
static const uint8_t KEY_PINS[] = {P0(17), P0(20), P0(22), P0(11), P1(0), P0(24)};
static const uint8_t KEY_COUNT = sizeof(KEY_PINS);
static const uint8_t PIN_LED = P0(15);
static const uint8_t PIN_VCC_ON = P0(13);  // HIGH powers the VCC pin (the screen)
static const uint32_t DEBOUNCE_MS = 5;

static const char *const KEY_NAMES[] = {"R1C1", "R1C2", "R1C3", "R2C1", "R2C2", "R2C3"};

// --- USB keyboard ------------------------------------------------------------

static const uint8_t HID_REPORT[] = {TUD_HID_REPORT_DESC_KEYBOARD()};
static Adafruit_USBD_HID usbKeyboard;

// Key presses waiting to be sent. Each is a press report, then a release report,
// sent as the host takes them, so a burst (letter plus space) isn't dropped.
struct Press {
  uint8_t modifier;  // HID modifier bits (KEYBOARD_MODIFIER_...)
  uint8_t keycode;   // HID key code
};
static Press queue[64];
static const uint8_t QUEUE_SIZE = sizeof(queue) / sizeof(queue[0]);
static uint8_t queueHead = 0, queueLen = 0;
static bool keyDownSent = false;

static void enqueue(uint8_t modifier, uint8_t keycode) {
  if (queueLen == QUEUE_SIZE) return;
  queue[(queueHead + queueLen) % QUEUE_SIZE] = Press{modifier, keycode};
  queueLen++;
}

// ASCII to HID key code, and whether it needs shift, for a US layout.
static const uint8_t ASCII_KEYS[128][2] = {HID_ASCII_TO_KEYCODE};

// The interpreter's modifier bits as HID modifier bits.
static uint8_t hidModifier(uint8_t bits) {
  return (bits & kb::MOD_SHIFT ? KEYBOARD_MODIFIER_LEFTSHIFT : 0) | (bits & kb::MOD_CMD ? KEYBOARD_MODIFIER_LEFTGUI : 0) |
         (bits & kb::MOD_ALT ? KEYBOARD_MODIFIER_LEFTALT : 0) | (bits & kb::MOD_CTRL ? KEYBOARD_MODIFIER_LEFTCTRL : 0);
}

// HID key code for one of the interpreter's non-character keys, or 0.
static uint8_t navKey(char c) {
  switch (c) {
    case kb::KEY_LEFT: return HID_KEY_ARROW_LEFT;
    case kb::KEY_RIGHT: return HID_KEY_ARROW_RIGHT;
    case kb::KEY_UP: return HID_KEY_ARROW_UP;
    case kb::KEY_DOWN: return HID_KEY_ARROW_DOWN;
    default: return 0;
  }
}

static bool isModPrefix(char c) { return (uint8_t)c > kb::MOD_PREFIX && (uint8_t)c <= (kb::MOD_PREFIX | 0x0f); }

// What to send for an interpreter character, or 0 for nothing. Morse has no
// case: letters are typed lowercase. US keyboard layout on the computer.
static char hidChar(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A' + 'a';
  if (c == kb::UNKNOWN) return 0;  // not a Morse code: type nothing
  if (c == kb::BACKSPACE || c == '\n' || (c >= ' ' && c < 127)) return c;
  return 0;
}

static void serviceKeyboard() {
  if (!TinyUSBDevice.mounted()) {  // no computer: don't save keys up for the next one
    queueLen = 0;
    keyDownSent = false;
    return;
  }
  if (!usbKeyboard.ready()) return;
  if (keyDownSent) {
    usbKeyboard.keyboardRelease(0);
    keyDownSent = false;
    return;
  }
  if (queueLen == 0) return;
  const Press p = queue[queueHead];
  queueHead = (queueHead + 1) % QUEUE_SIZE;
  queueLen--;
  uint8_t keys[6] = {p.keycode, 0, 0, 0, 0, 0};
  usbKeyboard.keyboardReport(0, p.modifier, keys);
  keyDownSent = true;
}

// --- Keys and interpreter -----------------------------------------------------

static kb::State state;
static trainer::Trainer coach(LAYOUT);
static bool keyDown[KEY_COUNT];
static uint32_t keyChangedAt[KEY_COUNT];
static uint32_t lastEventAt = 0;

static void printTyped(const kb::Output &out) {
  for (uint8_t i = 0; i < out.len; i++) {
    const char c = out.text[i];
    if (c == '\n') Serial.print("\\n");
    else if (c == kb::BACKSPACE) Serial.print("\\b");
    else if (isModPrefix(c)) Serial.printf("<mods %d>", c & 0x0f);
    else if (c == kb::KEY_LEFT) Serial.print("<left>");
    else if (c == kb::KEY_RIGHT) Serial.print("<right>");
    else if (c == kb::KEY_UP) Serial.print("<up>");
    else if (c == kb::KEY_DOWN) Serial.print("<down>");
    else Serial.print(c);
  }
}

static void handle(const kb::Output &out) {
  uint8_t mods = 0;  // from a modifier prefix, for the key after it
  for (uint8_t i = 0; i < out.len; i++) {
    const char c = out.text[i];
    if (isModPrefix(c)) {
      mods = c & 0x0f;
      continue;
    }
    uint8_t modifier = hidModifier(mods);
    mods = 0;
    uint8_t keycode = navKey(c);
    if (!keycode) {
      const char h = hidChar(c);
      if (!h) continue;
      keycode = ASCII_KEYS[(uint8_t)h][1];
      if (ASCII_KEYS[(uint8_t)h][0]) modifier |= KEYBOARD_MODIFIER_LEFTSHIFT;
    }
    enqueue(modifier, keycode);
  }
}

// --- Config -------------------------------------------------------------------

// Two, so a file with a mistake in it leaves the last good one in use.
static config::Config configs[2];
static uint8_t configInUse = 0;
static uint32_t configHash = 0;
static uint32_t noticeAt = 0;  // when a message went up, or 0
static const uint32_t NOTICE_MS = 4000;

// The config in use. Pointers into it are good until the next loadConfig().
static const config::Config &currentConfig() { return configs[configInUse]; }

static void notice(const char *text) {
  Serial.println(text);
  coach.notice(text);
  screen::show(coach.view());
  noticeAt = millis() | 1;
}

static void loadConfig() {
  config::Config &next = configs[configInUse ^ 1];
  const int32_t len = disk::readFile(config::FILE_NAME, next.text(), config::MAX_TEXT);
  char message[40];
  if (len < 0) {
    configHash = 0;
    return notice(len == fat::NOT_FOUND ? "config.md is missing" : len == fat::TOO_LONG ? "config.md is too long" : "can't read the disk");
  }
  // Computers also write to the disk without changing the file.
  uint32_t hash = 2166136261u;
  for (int32_t i = 0; i < len; i++) hash = (hash ^ (uint8_t)next.text()[i]) * 16777619u;
  if (hash == configHash) return;
  configHash = hash;
  if (!next.parse((uint16_t)len)) {
    snprintf(message, sizeof(message), "config line %u: %s", next.errorLine(), next.error());
    return notice(message);
  }
  configInUse ^= 1;
  for (uint8_t i = 0; i < next.count(); i++) {
    const config::Entry &e = next.entry(i);
    Serial.printf("config: %s = %s", e.key, e.command);
    for (uint8_t k = 0; k < e.paramCount; k++) Serial.printf(", %s: %s", next.param(e, k).name, next.param(e, k).value);
    Serial.println();
  }
  snprintf(message, sizeof(message), "config loaded: %u", next.count());
  notice(message);
}

void setup() {
  pinMode(PIN_VCC_ON, OUTPUT);
  digitalWrite(PIN_VCC_ON, HIGH);
  pinMode(PIN_LED, OUTPUT);
  for (uint8_t pin : KEY_PINS) pinMode(pin, INPUT_PULLUP);

  TinyUSBDevice.setManufacturerDescriptor("morse");
  TinyUSBDevice.setProductDescriptor("Morse keyboard");
  usbKeyboard.setBootProtocol(HID_ITF_PROTOCOL_KEYBOARD);
  usbKeyboard.setPollInterval(2);
  usbKeyboard.setReportDescriptor(HID_REPORT, sizeof(HID_REPORT));
  usbKeyboard.setStringDescriptor("Morse keyboard");
  usbKeyboard.begin();
  const bool haveDisk = disk::begin(config::FILE_NAME, config::DEFAULT_TEXT);
  // USB was already up for serial before setup(): reconnect so the computer
  // sees the keyboard and the disk too.
  if (TinyUSBDevice.mounted()) {
    TinyUSBDevice.detach();
    delay(10);
    TinyUSBDevice.attach();
  }

  Serial.begin(115200);
  kb::reset(state);

  // Reading keys comes before drawing: this task interrupts the screen's.
  vTaskPrioritySet(nullptr, TASK_PRIO_NORMAL);
  screen::begin(LAYOUT);
  screen::show(coach.view());
  if (haveDisk) loadConfig();
  else notice("no room for the disk");
}

void loop() {
  const uint32_t now = millis();
  kb::Output out;

  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    const bool down = digitalRead(KEY_PINS[i]) == LOW;
    if (down == keyDown[i] || now - keyChangedAt[i] < DEBOUNCE_MS) continue;
    keyDown[i] = down;
    keyChangedAt[i] = now;
    lastEventAt = now;
    kb::step(LAYOUT, state, i, down, out);
    Serial.printf("%8lu  %s %-4s ", (unsigned long)now, KEY_NAMES[i], down ? "down" : "up");
    printTyped(out);
    Serial.printf("  (last frame: draw %u, send %u ms)\n", screen::drawMs, screen::sendMs);
    handle(out);
    coach.update(state, out);
    screen::show(coach.view());
  }

  if (kb::canExpire(LAYOUT, state) && now - lastEventAt >= LAYOUT.timeoutMs) {
    kb::expire(LAYOUT, state, out);
    lastEventAt = now;
    Serial.printf("%8lu  timeout\n", (unsigned long)now);
    coach.update(state, out);
    screen::show(coach.view());
  }

  if (disk::changed()) loadConfig();
  if (noticeAt && now - noticeAt >= NOTICE_MS && (int32_t)(now - noticeAt) > 0) {
    noticeAt = 0;
    coach.notice("");
    screen::show(coach.view());
  }

  serviceKeyboard();
  // Red LED (P0.15): on while a letter is being keyed.
  digitalWrite(PIN_LED, state.len > 0 || state.held ? HIGH : LOW);
  delay(1);  // leaves the time between to the screen
}
