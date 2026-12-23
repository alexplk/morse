// Morse keyboard firmware: a USB keyboard with a screen and a few apps.
//
// Six keys are read, run through the layout interpreter (src/engine, ported
// from the web app), and whatever it types is sent to the computer as key
// presses. Pressing five or more keys puts it to sleep; typing a key from config.md
// (src/shell) wakes it into that app: the trainer (src/trainer), the plain
// keyboard or the Morse chart. USB serial prints each key event
// and what it typed, for debugging. It is also a USB disk with config.md on it,
// read again whenever it is saved (src/disk, src/config).
//
// Board: ProMicro nRF52840 (nice!nano clone). Built with the Adafruit nRF52
// core for the nRF52840 DK (pca10056) variant, whose Arduino pin numbers are
// the chip's own: P0.17 is 17, P1.00 is 32. See ../README.md.

#include <Adafruit_GFX.h>
#include <Adafruit_TinyUSB.h>
#include <InternalFileSystem.h>
#include <SPI.h>
#include <bluefruit.h>

#include "src/battery/battery.h"
#include "src/bt/bt.h"
#include "src/config/config.h"
#include "src/config/default_config.h"
#include "src/config/edit.h"
#include "src/disk/disk.h"
#include "src/disk/fat.h"
#include "src/engine/engine.h"
#include "src/engine/guard.h"
#include "src/midi/pad.h"
#include "src/layouts.h"
#include "src/screen.h"
#include "src/shell/pairs.h"
#include "src/shell/reader.h"
#include "src/shell/shell.h"
#include "src/trainer/draw.h"
#include "src/trainer/trainer.h"

// The layout to type with: one of the layouts in src/layouts.cpp.
static const kb::Layout &LAYOUT = kb::dotDashDoubleLast1;

static constexpr uint8_t P0(uint8_t n) { return n; }
static constexpr uint8_t P1(uint8_t n) { return 32 + n; }

// Key pins in layout key order: R1C1, R1C2, R1C3, R2C1, R2C2, R2C3.
static const uint8_t KEY_PINS[] = {P0(17), P0(20), P0(22), P0(11), P1(0), P0(24)};
static const uint8_t KEY_COUNT = sizeof(KEY_PINS);
static const uint8_t PIN_LED = P0(15);
static const uint32_t DEBOUNCE_MS = 5;

static const char *const KEY_NAMES[] = {"R1C1", "R1C2", "R1C3", "R2C1", "R2C2", "R2C3"};

static shell::Shell apps;
static pairs::Pairs pairList;  // the pair app
static reader::Reader configText;  // the config app

// --- Keyboard ------------------------------------------------------------

enum : uint8_t { REPORT_KEYS = 1, REPORT_MEDIA = 2 };
static const uint8_t HID_REPORT[] = {TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(REPORT_KEYS)),
                                     TUD_HID_REPORT_DESC_CONSUMER(HID_REPORT_ID(REPORT_MEDIA))};
static Adafruit_USBD_HID usbKeyboard;
static Adafruit_USBD_MIDI usbMidi;

// The media key held, and the one the other end last heard of.
static uint16_t mediaWant = 0, mediaSent = 0;
// R1C1 play, up louder, mute / previous, down quieter, next (HID consumer usages).
static const uint16_t MEDIA_KEYS[6] = {HID_USAGE_CONSUMER_PLAY_PAUSE, HID_USAGE_CONSUMER_VOLUME_INCREMENT,
                                       HID_USAGE_CONSUMER_MUTE, HID_USAGE_CONSUMER_SCAN_PREVIOUS,
                                       HID_USAGE_CONSUMER_VOLUME_DECREMENT, HID_USAGE_CONSUMER_SCAN_NEXT};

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
// Three or more keys down may be on the way to sleep: wait with sending, so
// what they do on the way (commit, then dot, then dash is an arrow) isn't typed.
static bool holdBack = false;
static uint8_t queuedBefore = 0;  // queueLen when it started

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

// Sends one press or release over whatever the running app types to. False: later.
static bool sendKey(uint8_t modifier, uint8_t keycode) {
  if (apps.bluetooth()) return bt::send(modifier, keycode);
  if (!usbKeyboard.ready()) return false;
  uint8_t keys[6] = {keycode, 0, 0, 0, 0, 0};
  return usbKeyboard.keyboardReport(REPORT_KEYS, modifier, keys);
}

static bool sendMedia(uint16_t usage) {
  if (apps.bluetooth()) return bt::sendMedia(usage);
  return usbKeyboard.ready() && usbKeyboard.sendReport16(REPORT_MEDIA, usage);
}

// --- MIDI ------------------------------------------------------------------------

static void sendMidi(uint8_t status, uint8_t data1, uint8_t data2) {
  if (apps.bluetooth()) return bt::sendMidi(status, data1, data2);
  if (!TinyUSBDevice.mounted()) return;
  const uint8_t packet[4] = {(uint8_t)(status >> 4), status, data1, data2};  // cable 0
  usbMidi.writePacket(packet);
}

static bool sounding[midi::KEYS];

static void playKey(uint8_t key, bool down) {
  const midi::Pad &pad = apps.pad();
  if (down == sounding[key]) return;
  sounding[key] = down;
  Serial.printf("%8lu  %s %s\n", (unsigned long)millis(), KEY_NAMES[key], down ? "note on" : "note off");
  for (uint8_t i = 0; i < pad.count[key]; i++)
    sendMidi((uint8_t)((down ? 0x90 : 0x80) | pad.channel), pad.notes[key][i], down ? pad.velocity : 0);
}

static void silence() {
  if (apps.app() == shell::App::Midi)
    for (uint8_t k = 0; k < midi::KEYS; k++) playKey(k, false);
}

static void serviceKeyboard() {
  // Nobody there: don't save keys up for later.
  if (apps.bluetooth() ? bt::state() != bt::State::Connected : !TinyUSBDevice.mounted()) {
    queueLen = 0;
    keyDownSent = false;
    mediaSent = mediaWant = 0;
    return;
  }
  if (keyDownSent) {
    if (sendKey(0, 0)) keyDownSent = false;
    return;
  }
  if (mediaWant != mediaSent) {
    if (sendMedia(mediaWant)) mediaSent = mediaWant;
    return;
  }
  if (queueLen == 0 || holdBack) return;
  const Press p = queue[queueHead];
  if (!sendKey(p.modifier, p.keycode)) return;
  queueHead = (queueHead + 1) % QUEUE_SIZE;
  queueLen--;
  keyDownSent = true;
}

// --- Keys and interpreter -----------------------------------------------------

static kb::State state;
static kb::Guard keyGuard;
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

static shell::Link currentLink() {
  if (!apps.bluetooth()) return TinyUSBDevice.mounted() ? shell::Link::Usb : shell::Link::None;
  switch (bt::state()) {
    case bt::State::Pairing: return shell::Link::BtPairing;
    case bt::State::Looking: return shell::Link::BtLooking;
    case bt::State::Connected:
      if (apps.app() == shell::App::Midi && !bt::midiReady()) return shell::Link::BtNotListening;
      return shell::Link::BtConnected;
    default: return shell::Link::None;
  }
}

static battery::Reading batteryNow;
static uint32_t batteryAt = 0;
static const uint32_t BATTERY_MS = 2000;

static void refresh() {
  static shell::View view;
  apps.fill(view, coach.view(), currentLink());
  view.held = (uint8_t)keyGuard.held;
  if (view.app == shell::App::Pair) pairList.fill(view.pairs, currentConfig(), bt::isPaired);
  if (view.app == shell::App::Battery) view.battery = batteryNow;
  if (view.app == shell::App::Config) configText.fill(view.config, trainer::charWidth, trainer::ROW_WIDTH);
  screen::show(view);
}

static void notice(const char *text) {
  Serial.println(text);
  coach.notice(text);
  refresh();
  noticeAt = millis() | 1;
}

// Something must be able to wake the device: without a good config, the built-in one.
static void useDefaults() {
  if (shell::firstApp(currentConfig())) return;
  config::Config &c = configs[configInUse];
  strcpy(c.text(), config::DEFAULT_TEXT);
  c.parse(sizeof(config::DEFAULT_TEXT) - 1);
}

static void loadConfig() {
  config::Config &next = configs[configInUse ^ 1];
  const int32_t len = disk::readFile(config::FILE_NAME, next.text(), config::MAX_TEXT);
  char message[40];
  if (len < 0) {
    configHash = 0;
    useDefaults();
    return notice(len == fat::NOT_FOUND ? "config.md is missing" : len == fat::TOO_LONG ? "config.md is too long" : "can't read the disk");
  }
  // Computers also write to the disk without changing the file.
  uint32_t hash = 2166136261u;
  for (int32_t i = 0; i < len; i++) hash = (hash ^ (uint8_t)next.text()[i]) * 16777619u;
  if (hash == configHash) return;
  configHash = hash;
  if (!next.parse((uint16_t)len)) {
    snprintf(message, sizeof(message), "config line %u: %s", next.errorLine(), next.error());
    useDefaults();
    return notice(message);
  }
  if (!shell::firstApp(next)) {
    useDefaults();
    return notice("config has no apps");
  }
  configInUse ^= 1;
  for (uint8_t i = 0; i < next.count(); i++) {
    const config::Entry &e = next.entry(i);
    Serial.printf("config: %s = %s", e.key, e.command ? e.command : "-");
    for (uint8_t k = 0; k < e.paramCount; k++) Serial.printf(", %s: %s", next.param(e, k).name, next.param(e, k).value);
    Serial.println();
  }
  if (const config::Entry *e = shell::hidden(next)) snprintf(message, sizeof(message), "/%.12s can't be reached", e->key);
  else snprintf(message, sizeof(message), "config loaded: %u", next.count());
  notice(message);
}

// --- Sleep --------------------------------------------------------------------

// Asleep the chip keeps its memory and stops until a key goes down. (Its deepest
// sleep saves about a microamp more, but restarts it, losing the first letters.)

static const uint8_t KEY_EXIT = 0, KEY_UP = 1, KEY_DOWN = 4;  // in the apps that show things
static const uint8_t SLEEP_KEYS = 5;  // this many down at once, any of them
static const uint32_t PAIR_AGAIN_MS = 3000;
static const uint32_t WORD_MS = 3000;  // a pause this long starts the word over
static SemaphoreHandle_t wakeSignal;

static void onKeyPin() {
  BaseType_t woken = pdFALSE;
  xSemaphoreGiveFromISR(wakeSignal, &woken);
  portYIELD_FROM_ISR(woken);
}

static void waitForKey() {
  xSemaphoreTake(wakeSignal, 0);
  for (uint8_t pin : KEY_PINS) attachInterrupt(pin, onKeyPin, FALLING);
  bool pressed = false;  // since the keys were last read
  for (uint8_t i = 0; i < KEY_COUNT; i++) pressed |= (digitalRead(KEY_PINS[i]) == LOW) != keyDown[i];
  // On USB, look now and then whether the config changed.
  if (!pressed) pressed = xSemaphoreTake(wakeSignal, ms2tick(TinyUSBDevice.mounted() ? 100 : 2000)) == pdTRUE;
  for (uint8_t pin : KEY_PINS) detachInterrupt(pin);
  if (pressed) lastEventAt = millis();
}

static void goToSleep() {
  Serial.println("asleep");
  queueLen = 0;
  kb::reset(state);
  coach.reset();
  noticeAt = 0;
  silence();
  mediaWant = 0;
  serviceKeyboard();
  if (apps.bluetooth()) bt::stop();
  apps.sleep();
  refresh();
}

static void readBattery() {
  batteryNow = battery::read();
  batteryAt = millis();
  Serial.printf("battery: VDDH %u mV, USB %s\n", batteryNow.millivolts, batteryNow.usb ? "in" : "out");
}

// The file itself, mistakes and all, not what was understood of it.
static void readConfigText() {
  const int32_t len = disk::readFile(config::FILE_NAME, configText.text(), config::MAX_TEXT);
  configText.setLength(len > 0 ? (uint16_t)len : 0);
}

static void startApp(const config::Entry &entry) {
  Serial.printf("start /%s: %s\n", entry.key, entry.command);
  apps.start(currentConfig(), entry);
  pairList.open();
  if (apps.app() == shell::App::Battery) readBattery();
  if (apps.app() == shell::App::Config) {
    readConfigText();
    configText.top();
  }
  memset(sounding, 0, sizeof(sounding));
  const bt::Profile profile = apps.app() == shell::App::Midi ? bt::Profile::Midi : bt::Profile::Keyboard;
  if (apps.bluetooth() && !bt::start(apps.bluetooth(), profile)) Serial.println("Bluetooth can't start");
  refresh();
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  for (uint8_t pin : KEY_PINS) pinMode(pin, INPUT_PULLUP);

  TinyUSBDevice.setManufacturerDescriptor("morse");
  TinyUSBDevice.setProductDescriptor("Morse keyboard");
  usbKeyboard.setBootProtocol(HID_ITF_PROTOCOL_KEYBOARD);
  usbKeyboard.setPollInterval(2);
  usbKeyboard.setReportDescriptor(HID_REPORT, sizeof(HID_REPORT));
  usbKeyboard.setStringDescriptor("Morse keyboard");
  usbKeyboard.begin();
  usbMidi.setStringDescriptor("Morse keyboard");
  usbMidi.begin();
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
  wakeSignal = xSemaphoreCreateBinary();
  if (haveDisk) {
    loadConfig();
  } else {
    useDefaults();
    notice("no room for the disk");
  }
  // Just plugged in or reset: start the first app, so there is something to see.
  startApp(*shell::firstApp(currentConfig()));
}

// Adds or deletes the device picked in the pair app, in config.md too.
static void changePairs(bool add) {
  char key[24], device[24];
  strcpy(key, pairList.entryKey());
  strcpy(device, pairList.device());
  Serial.printf("%s /%s, bt: %s\n", add ? "add" : "delete", key, device);

  // From the file itself, in the spare config's space: loadConfig() reads it again.
  char *text = configs[configInUse ^ 1].text();
  int32_t len = disk::readFile(config::FILE_NAME, text, config::MAX_TEXT);
  if (len >= 0) {
    len = add ? config::addKeyboard(text, (uint16_t)len, config::MAX_TEXT, key, device)
              : config::removeEntry(text, (uint16_t)len, key);
  }
  if (len < 0 || !disk::writeFile(config::FILE_NAME, text, (uint32_t)len)) {
    pairList.fail("Can't save");
    return refresh();
  }
  // A new device starts unpaired. Entries with the same name share a pairing.
  if (add || pairs::named(currentConfig(), device) < 2) bt::forget(device);
  loadConfig();
  const config::Entry *e = currentConfig().find(key);
  if (add && e) return startApp(*e);  // waits to be paired
  if (add || e) pairList.fail("Check config.md");  // a mistake elsewhere in it
  refresh();
}

static void readKey(uint8_t i, bool down) {
  const uint32_t now = millis();
  lastEventAt = now;
  uint8_t held = 0;
  for (bool k : keyDown) held += k;
  if (held >= 3 && !holdBack) queuedBefore = queueLen;
  holdBack = held >= 3;
  const kb::Verdict verdict = kb::guard(LAYOUT, keyGuard, state, i, down);
  if (down && held >= SLEEP_KEYS) return goToSleep();

  kb::Output out;
  out.clear();
  if (apps.app() == shell::App::Morse) {
    if (!down) return;
    if (i == KEY_EXIT) return goToSleep();  // later: back to the app it was opened from
    if (i == KEY_UP || i == KEY_DOWN) apps.turnPage(i == KEY_UP ? -1 : 1);
    return refresh();
  }

  if (apps.media()) {
    if (down) mediaWant = MEDIA_KEYS[i];
    else if (mediaWant == MEDIA_KEYS[i]) mediaWant = 0;
    return refresh();
  }
  if (apps.app() == shell::App::Midi) {
    playKey(i, down);
    return refresh();
  }
  if (apps.app() == shell::App::Config) {
    if (!down) return;
    if (i == KEY_EXIT) return goToSleep();
    if (i == KEY_UP || i == KEY_DOWN) configText.scroll(i == KEY_UP ? -1 : 1);
    return refresh();
  }
  if (apps.app() == shell::App::Battery) {
    if (!down && i == KEY_EXIT && !keyGuard.held) goToSleep();
    return;
  }
  if (apps.app() == shell::App::Pair) {
    const pairs::Do what = pairList.key(currentConfig(), i, down, (uint8_t)keyGuard.held, now);
    if (what == pairs::Do::Exit) return goToSleep();
    if (what != pairs::Do::Nothing) return changePairs(what == pairs::Do::Add);
    return refresh();
  }

  if (verdict != kb::Verdict::Pass) {
    if (verdict == kb::Verdict::Dropped) {
      Serial.printf("%8lu  combination ignored\n", (unsigned long)now);
      if (holdBack) queueLen = queuedBefore;  // what its keys did on the way
      coach.update(state, out);
      refresh();
    }
    return;
  }

  kb::step(LAYOUT, state, i, down, out);
  Serial.printf("%8lu  %s %-4s ", (unsigned long)now, KEY_NAMES[i], down ? "down" : "up");
  printTyped(out);
  Serial.printf("  (last frame: draw %u, send %u ms)\n", screen::drawMs, screen::sendMs);

  if (apps.app() == shell::App::Asleep) {
    // Arrows mode has no use here, and would swallow the next letters.
    if (state.mode >= 0 && !LAYOUT.modes[state.mode].untilRelease) kb::reset(state);
    if (const config::Entry *e = apps.typed(currentConfig(), out)) startApp(*e);
    return;
  }
  if (down) apps.typing();
  if (apps.typesToUsb() || apps.bluetooth()) handle(out);
  coach.update(state, out);
  refresh();
}

void loop() {
  const uint32_t now = millis();

  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    const bool down = digitalRead(KEY_PINS[i]) == LOW;
    if (down == keyDown[i] || now - keyChangedAt[i] < DEBOUNCE_MS) continue;
    keyDown[i] = down;
    keyChangedAt[i] = now;
    readKey(i, down);
  }

  if (kb::canExpire(LAYOUT, state) && now - lastEventAt >= LAYOUT.timeoutMs && (int32_t)(now - lastEventAt) > 0) {
    kb::Output out;
    kb::expire(LAYOUT, state, out);
    Serial.printf("%8lu  timeout\n", (unsigned long)now);
    coach.update(state, out);
    refresh();
  }

  if (disk::changed()) {
    loadConfig();
    readBattery();  // for the log
    if (apps.app() == shell::App::Config) {
      readConfigText();
      refresh();
    }
  }
  if (apps.app() == shell::App::Battery && now - batteryAt >= BATTERY_MS && (int32_t)(now - batteryAt) > 0) {
    readBattery();
    refresh();
  }
  if (noticeAt && now - noticeAt >= NOTICE_MS && (int32_t)(now - noticeAt) > 0) {
    noticeAt = 0;
    coach.notice("");
    refresh();
  }
  static bool usbWas = false;
  if (TinyUSBDevice.mounted() != usbWas) {
    usbWas = !usbWas;
    refresh();
  }

  if (bt::poll()) {
    static const char *const NAMES[] = {"off", "pairing", "looking", "connected"};
    Serial.printf("bluetooth: %s%s\n", NAMES[(int)bt::state()], bt::midiReady() ? ", MIDI listening" : "");
    if (bt::state() == bt::State::Connected) coach.reset();  // what was typed to nobody
    refresh();
  }
  // Top left alone, held: pair with another device under this name.
  if (bt::state() == bt::State::Looking && state.held == 1u << KEY_EXIT && millis() - lastEventAt >= PAIR_AGAIN_MS) {
    bt::forget();
    kb::reset(state);
    coach.reset();
    refresh();
  }

  serviceKeyboard();
  // Red LED (P0.15): on while a letter is being keyed.
  digitalWrite(PIN_LED, state.len > 0 || state.held ? HIGH : LOW);

  const uint32_t quiet = millis() - lastEventAt;
  if (apps.app() == shell::App::Message && quiet >= NOTICE_MS) goToSleep();
  if (apps.app() == shell::App::Asleep && quiet >= WORD_MS) {
    apps.forget();
    kb::reset(state);
    digitalWrite(PIN_LED, LOW);
    waitForKey();
  } else {
    delay(1);  // leaves the time between to the screen
  }
}
