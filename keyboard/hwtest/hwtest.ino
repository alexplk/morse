// Hardware test for the keyboard board (ProMicro nRF52840 / nice!nano clone).
// Blinks the red LED, powers VCC, and over USB serial prints every button
// press and release; a passive buzzer on 008 clicks on each press.
//
// Build for the Adafruit nRF52 core's nRF52840 DK (pca10056) variant: its
// Arduino pin numbers are the chip's own, so P0.17 is 17 and P1.00 is 32.

#include <Adafruit_TinyUSB.h>  // USB serial

static constexpr uint8_t P0(uint8_t n) { return n; }
static constexpr uint8_t P1(uint8_t n) { return 32 + n; }

static const uint8_t PIN_LED = P0(15);
static const uint8_t PIN_VCC_ON = P0(13);  // HIGH powers the VCC pin
static const uint8_t PIN_BUZZER = P0(8);

struct Button {
  const char *name;
  uint8_t pin;
  bool down;
};

static Button buttons[] = {
  {"R1C1", P0(17), false}, {"R1C2", P0(20), false}, {"R1C3", P0(22), false},
  {"R2C1", P0(24), false}, {"R2C2", P1(0), false},  {"R2C3", P0(11), false},
  {"EXTRA", P1(4), false},
};

void setup() {
  pinMode(PIN_VCC_ON, OUTPUT);
  digitalWrite(PIN_VCC_ON, HIGH);
  pinMode(PIN_LED, OUTPUT);
  for (Button &b : buttons) pinMode(b.pin, INPUT_PULLUP);
  Serial.begin(115200);
}

void loop() {
  static uint32_t lastBeat = 0;
  const uint32_t now = millis();

  for (Button &b : buttons) {
    const bool down = digitalRead(b.pin) == LOW;
    if (down == b.down) continue;
    b.down = down;
    Serial.printf("%8lu  %-5s %s\n", (unsigned long)now, b.name, down ? "down" : "up");
    if (down) tone(PIN_BUZZER, 2700, 15);
  }

  if (now - lastBeat >= 1000) {
    lastBeat = now;
    Serial.print("keyboard hwtest, held:");
    for (const Button &b : buttons) if (b.down) Serial.printf(" %s", b.name);
    Serial.println();
  }
  digitalWrite(PIN_LED, (now / 250) % 2);
  delay(5);  // also debounces
}
