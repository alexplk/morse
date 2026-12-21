#include "screen.h"

#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Arduino.h>
#include <SPI.h>
#include <string.h>

#include "trainer/draw.h"

namespace screen {

// Arduino pin numbers are the chip's: P0.n is n, P1.n is 32 + n (../README.md, wiring).
static const uint8_t PIN_SCK = 31;
static const uint8_t PIN_MOSI = 29;
static const uint8_t PIN_MISO = 32 + 6;  // not wired: the screen only listens
static const uint8_t PIN_RST = 2;
static const uint8_t PIN_DC = 32 + 15;
static const uint8_t PIN_CS = 32 + 13;
static const uint8_t PIN_BLK = 32 + 11;

// The nRF52840's 32 MHz SPI block.
static SPIClass spi(NRF_SPIM3, PIN_MISO, PIN_SCK, PIN_MOSI);
static Adafruit_ST7789 tft(&spi, PIN_CS, PIN_DC, PIN_RST);

volatile uint16_t drawMs = 0, sendMs = 0;

static const kb::Layout *layout;
static trainer::View next;  // written by show(), under a critical section
static TaskHandle_t task = nullptr;

static uint16_t frame[trainer::WIDTH * trainer::HEIGHT];
static uint32_t sent[trainer::HEIGHT];  // checksum of each row on the screen
static bool first = true;

static uint32_t checksum(const uint16_t *row) {
  const uint32_t *p = (const uint32_t *)row;
  uint32_t h = 2166136261u;
  for (int i = 0; i < trainer::WIDTH / 2; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

static void sendRows(int from, int to) {
  tft.startWrite();
  tft.setAddrWindow(0, from, trainer::WIDTH, to - from);
  // One transfer holds at most 64 KB.
  for (int y = from; y < to; y += 32) {
    const int rows = min(32, to - y);
    tft.writePixels(frame + y * trainer::WIDTH, (uint32_t)rows * trainer::WIDTH, true, true);
  }
  tft.endWrite();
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
  first = false;
}

static void run(void *) {
  // The library only starts the board's own SPI ports, not a custom one.
  spi.begin();
  tft.init(trainer::HEIGHT, trainer::WIDTH);  // the panel's own size, upright
  tft.setSPISpeed(32000000);
  tft.setRotation(1);  // landscape, turned 90° counter-clockwise from its labels
  static trainer::View view;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    taskENTER_CRITICAL();
    view = next;
    taskEXIT_CRITICAL();
    const uint32_t t0 = millis();
    trainer::draw(view, *layout, frame);
    const uint32_t t1 = millis();
    send();
    drawMs = t1 - t0;
    sendMs = millis() - t1;
    digitalWrite(PIN_BLK, HIGH);  // lit once there is something to see
  }
}

void begin(const kb::Layout &l) {
  layout = &l;
  pinMode(PIN_BLK, OUTPUT);
  digitalWrite(PIN_BLK, LOW);
  xTaskCreate(run, "screen", 1024, nullptr, TASK_PRIO_LOW, &task);
}

void show(const trainer::View &view) {
  if (!task) return;
  taskENTER_CRITICAL();
  next = view;
  taskEXIT_CRITICAL();
  xTaskNotifyGive(task);
}

}  // namespace screen
