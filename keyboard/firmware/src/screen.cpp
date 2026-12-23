#include "screen.h"

#include <Arduino.h>
#include <SPI.h>
#include <string.h>

#include "trainer/draw.h"

namespace screen {

// Arduino pin numbers are the chip's: P0.n is n, P1.n is 32 + n (../README.md, wiring).
static const uint8_t PIN_VCC_ON = 13;  // HIGH powers the VCC pin
static const uint8_t PIN_SCK = 31;
static const uint8_t PIN_MOSI = 29;
static const uint8_t PIN_MISO = 32 + 6;  // not wired: the screen only listens
static const uint8_t PIN_RST = 2;
static const uint8_t PIN_DC = 32 + 15;
static const uint8_t PIN_CS = 32 + 13;
static const uint8_t PIN_BLK = 32 + 11;
static const uint8_t PINS[] = {PIN_SCK, PIN_MOSI, PIN_RST, PIN_DC, PIN_CS};

// The nRF52840's 32 MHz SPI block.
static SPIClass spi(NRF_SPIM3, PIN_MISO, PIN_SCK, PIN_MOSI);

volatile uint16_t drawMs = 0, sendMs = 0;

static const kb::Layout *layout;
static shell::View next;  // written by show(), under a critical section
static TaskHandle_t task = nullptr;

static uint16_t frame[trainer::WIDTH * trainer::HEIGHT];
static uint32_t sent[trainer::HEIGHT];  // checksum of each row on the screen
static bool on = false, first = true;

// --- The panel ------------------------------------------------------------------

static void command(uint8_t c, const uint8_t *data = nullptr, uint32_t len = 0) {
  static uint8_t buf[8];  // the SPI block reads memory only, not flash
  buf[0] = c;
  digitalWrite(PIN_CS, LOW);
  digitalWrite(PIN_DC, LOW);
  spi.transfer(buf, nullptr, 1);
  digitalWrite(PIN_DC, HIGH);
  if (len) {
    memcpy(buf, data, len);
    spi.transfer(buf, nullptr, len);
  }
  digitalWrite(PIN_CS, HIGH);
}

// The core takes this pin for its LED and switches it whenever it writes to flash
// (saving a Bluetooth pairing, or config.md). Driven by a GPIOTE channel instead,
// the pin ignores that. attachInterrupt() uses channels from 0 up.
static const uint8_t POWER_CHANNEL = 7;

static void beginPower() {
  NRF_GPIOTE->CONFIG[POWER_CHANNEL] = GPIOTE_CONFIG_MODE_Task << GPIOTE_CONFIG_MODE_Pos |
                                      (uint32_t)PIN_VCC_ON << GPIOTE_CONFIG_PSEL_Pos |
                                      GPIOTE_CONFIG_POLARITY_None << GPIOTE_CONFIG_POLARITY_Pos |
                                      GPIOTE_CONFIG_OUTINIT_Low << GPIOTE_CONFIG_OUTINIT_Pos;
}

static void power(bool up) {
  if (up) NRF_GPIOTE->TASKS_SET[POWER_CHANNEL] = 1;
  else NRF_GPIOTE->TASKS_CLR[POWER_CHANNEL] = 1;
}

static void turnOn() {
  power(true);
  delay(5);
  for (uint8_t pin : PINS) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  spi.begin();
  spi.beginTransaction(SPISettings(32000000, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_RST, LOW);
  delay(1);
  digitalWrite(PIN_RST, HIGH);
  delay(120);
  const uint8_t colors = 0x55;  // 16 bits
  const uint8_t turn = 0xa0;    // landscape, 90° counter-clockwise from its labels
  command(0x11);  // out of its own sleep
  delay(5);
  command(0x3a, &colors, 1);
  command(0x36, &turn, 1);
  command(0x21);  // inverted: IPS
  first = true;
  on = true;
}

static void turnOff() {
  digitalWrite(PIN_BLK, LOW);
  command(0x28);
  spi.endTransaction();
  spi.end();
  // Nothing may feed the panel through its signals once its power is off.
  for (uint8_t pin : PINS) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }
  power(false);
  on = false;
}

static uint32_t checksum(const uint16_t *row) {
  const uint32_t *p = (const uint32_t *)row;
  uint32_t h = 2166136261u;
  for (int i = 0; i < trainer::WIDTH / 2; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

static void sendRows(int from, int to) {
  const int x0 = 20, x1 = x0 + trainer::WIDTH - 1;  // the glass shows 280 of the chip's 320
  const uint8_t columns[4] = {(uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1};
  const uint8_t rows[4] = {0, (uint8_t)from, 0, (uint8_t)(to - 1)};
  command(0x2a, columns, 4);
  command(0x2b, rows, 4);
  command(0x2c);
  digitalWrite(PIN_CS, LOW);
  // One transfer holds at most 64 KB.
  for (int y = from; y < to; y += 32) {
    const int n = min(32, to - y);
    spi.transfer(frame + y * trainer::WIDTH, nullptr, (uint32_t)n * trainer::WIDTH * 2);
  }
  digitalWrite(PIN_CS, HIGH);
}

// Sends each run of rows that changed.
static void send() {
  int from = -1;
  for (int y = 0; y <= trainer::HEIGHT; y++) {
    bool changed = false;
    if (y < trainer::HEIGHT) {
      const uint32_t h = checksum(frame + y * trainer::WIDTH);
      changed = first || h != sent[y];
      sent[y] = h;
    }
    if (changed && from < 0) from = y;
    if (!changed && from >= 0) {
      sendRows(from, y);
      from = -1;
    }
  }
}

// --------------------------------------------------------------------------------

static void draw(const shell::View &v) {
  switch (v.app) {
    case shell::App::Morse: return trainer::drawChart(v.page, frame);
    case shell::App::Pair: return trainer::drawPairs(v.pairs, *layout, frame);
    case shell::App::Battery: return trainer::drawBattery(v.battery, frame);
    case shell::App::Config: return trainer::drawText(v.config, frame);
    case shell::App::Midi: return trainer::drawKeys(v.title, v.detail, v.hint, v.keys, v.media, v.held, *layout, frame);
    case shell::App::Message: return trainer::drawMessage(v.title, v.detail, frame);
    case shell::App::Keyboard:
      if (v.media) return trainer::drawKeys(v.title, v.detail, v.hint, v.keys, v.media, v.held, *layout, frame);
      return trainer::draw(v.trainer, *layout, frame, v.title, v.detail, v.hint);
    default: return trainer::draw(v.trainer, *layout, frame, v.title, v.detail, v.hint);
  }
}

static void run(void *) {
  static shell::View view;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    taskENTER_CRITICAL();
    view = next;
    taskEXIT_CRITICAL();
    if (view.app == shell::App::Asleep) {
      if (on) turnOff();
      continue;
    }
    if (!on) turnOn();
    const uint32_t t0 = millis();
    draw(view);
    const uint32_t t1 = millis();
    send();
    drawMs = t1 - t0;
    sendMs = millis() - t1;
    if (first) {  // lit once there is something to see
      command(0x29);
      digitalWrite(PIN_BLK, HIGH);
      first = false;
    }
  }
}

void begin(const kb::Layout &l) {
  layout = &l;
  for (uint8_t pin : PINS) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }
  pinMode(PIN_BLK, OUTPUT);
  digitalWrite(PIN_BLK, LOW);
  beginPower();
  xTaskCreate(run, "screen", 1024, nullptr, TASK_PRIO_LOW, &task);
}

void show(const shell::View &view) {
  if (!task) return;
  taskENTER_CRITICAL();
  next = view;
  taskEXIT_CRITICAL();
  xTaskNotifyGive(task);
}

}  // namespace screen
