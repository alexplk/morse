// Morse keyboard firmware, step 1: a USB keyboard.
//
// Six keys are read, run through the layout interpreter (src/engine, ported
// from the web app), and whatever it types is sent to the computer as key
// presses. USB serial prints each key event and what it typed, for debugging.
//
// Board: ProMicro nRF52840 (nice!nano clone). Built with the Adafruit nRF52
// core for the nRF52840 DK (pca10056) variant, whose Arduino pin numbers are
// the chip's own: P0.17 is 17, P1.00 is 32. See ../README.md.

#include <Adafruit_TinyUSB.h>

#include "src/engine/engine.h"
#include "src/layouts.h"

// The layout to type with: one of the layouts in src/layouts.cpp.
static const kb::Layout &LAYOUT = kb::dotDashDoubleLast1;

static constexpr uint8_t P0(uint8_t n) { return n; }
static constexpr uint8_t P1(uint8_t n) { return 32 + n; }

// Key pins in layout key order: R1C1, R1C2, R1C3, R2C1, R2C2, R2C3.
static const uint8_t KEY_PINS[] = {P0(17), P0(20), P0(22), P0(24), P1(0), P0(11)};
static const uint8_t KEY_COUNT = sizeof(KEY_PINS);
static const uint8_t PIN_LED = P0(15);
static const uint8_t PIN_VCC_ON = P0(13);  // HIGH powers the VCC pin (the screen, later)
static const uint32_t DEBOUNCE_MS = 5;

static const char *const KEY_NAMES[] = {"R1C1", "R1C2", "R1C3", "R2C1", "R2C2", "R2C3"};

// --- USB keyboard ------------------------------------------------------------

static const uint8_t HID_REPORT[] = {TUD_HID_REPORT_DESC_KEYBOARD()};
static Adafruit_USBD_HID usbKeyboard;

// Characters waiting to be typed. Each is a press report, then a release report,
// sent as the host takes them, so a burst (letter plus space) isn't dropped.
static char queue[64];
static uint8_t queueHead = 0, queueLen = 0;
static bool keyDownSent = false;

static void enqueue(char c) {
  if (queueLen == sizeof(queue)) return;
  queue[(queueHead + queueLen) % sizeof(queue)] = c;
  queueLen++;
}

// What to send for an interpreter character, or 0 for nothing. Morse has no
// case: letters are typed lowercase. US keyboard layout on the computer.
static char hidChar(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A' + 'a';
  if (c == kb::UNKNOWN) return 0;  // not a Morse code: type nothing
  if (c == kb::BACKSPACE || c == '\n' || (c >= ' ' && c < 127)) return c;
  return 0;
}

static void serviceKeyboard() {
  if (!TinyUSBDevice.mounted() || !usbKeyboard.ready()) return;
  if (keyDownSent) {
    usbKeyboard.keyboardRelease(0);
    keyDownSent = false;
    return;
  }
  if (queueLen == 0) return;
  const char c = queue[queueHead];
  queueHead = (queueHead + 1) % sizeof(queue);
  queueLen--;
  usbKeyboard.keyboardPress(0, c);
  keyDownSent = true;
}

// --- Keys and interpreter -----------------------------------------------------

static kb::State state;
static bool keyDown[KEY_COUNT];
static uint32_t keyChangedAt[KEY_COUNT];
static uint32_t lastEventAt = 0;

static void printTyped(const kb::Output &out) {
  for (uint8_t i = 0; i < out.len; i++) {
    const char c = out.text[i];
    if (c == '\n') Serial.print("\\n");
    else if (c == kb::BACKSPACE) Serial.print("\\b");
    else Serial.print(c);
  }
}

static void handle(const kb::Output &out) {
  for (uint8_t i = 0; i < out.len; i++) {
    const char c = hidChar(out.text[i]);
    if (c) enqueue(c);
  }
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
  // USB was already up for serial before setup(): reconnect so the computer
  // sees the keyboard too.
  if (TinyUSBDevice.mounted()) {
    TinyUSBDevice.detach();
    delay(10);
    TinyUSBDevice.attach();
  }

  Serial.begin(115200);
  kb::reset(state);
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
    Serial.println();
    handle(out);
  }

  if (kb::canExpire(LAYOUT, state) && now - lastEventAt >= LAYOUT.timeoutMs) {
    kb::expire(LAYOUT, state, out);
    lastEventAt = now;
    Serial.printf("%8lu  timeout\n", (unsigned long)now);
  }

  serviceKeyboard();
  // Red LED (P0.15): on while a letter is being keyed.
  digitalWrite(PIN_LED, state.len > 0 || state.held ? HIGH : LOW);
}
