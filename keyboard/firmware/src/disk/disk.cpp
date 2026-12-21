#include "disk.h"

#include <Adafruit_TinyUSB.h>
#include <Arduino.h>
#include <nrf_sdm.h>
#include <nrf_soc.h>

#include "fat.h"

// From the linker script: where the firmware ends in flash.
extern "C" uint32_t __etext, __data_start__, __data_end__;

namespace disk {

static const uint32_t PAGE = 4096;  // flash is erased a page at a time
static const uint32_t END = 0xED000;  // the core's own storage starts here
static const uint32_t START = END - fat::SECTORS * fat::SECTOR;
static const uint32_t NO_PAGE = 0;
static const uint32_t SETTLE_MS = 700;

static Adafruit_USBD_MSC usbDisk;
static SemaphoreHandle_t lock;

// One page is collected in memory, so a run of small writes erases it once. The
// core has the same (flash_nrf5x), but it blinks LED_BUILTIN with every write,
// and that is P0.13, the screen's power switch.
static uint8_t page[PAGE] __attribute__((aligned(4)));
static uint32_t pageAt = NO_PAGE;
static volatile uint32_t lastWrite = 0;
static volatile bool written = false;

// With Bluetooth running these calls only start the work: wait until it shows.
static bool waitFor(const void *flash, const uint8_t *want, uint32_t len) {
  for (uint8_t i = 0; i < 200; i++) {
    bool same = true;
    for (uint32_t k = 0; k < len && same; k++) same = ((const volatile uint8_t *)flash)[k] == (want ? want[k] : 0xff);
    if (same) return true;
    delay(1);
  }
  return false;
}

static void flush() {
  if (pageAt == NO_PAGE) return;
  if (memcmp((const void *)pageAt, page, PAGE) != 0) {
    for (uint8_t attempt = 0; attempt < 3; attempt++) {
      sd_flash_page_erase(pageAt / PAGE);
      if (!waitFor((const void *)pageAt, nullptr, PAGE)) continue;
      const uint32_t half = PAGE / 2;
      bool ok = true;
      for (uint32_t at = 0; at < PAGE && ok; at += half) {
        sd_flash_write((uint32_t *)(pageAt + at), (const uint32_t *)(page + at), half / 4);
        ok = waitFor((const void *)(pageAt + at), page + at, half);
      }
      if (ok) break;
    }
  }
  pageAt = NO_PAGE;
}

static void readSector(uint32_t sector, uint8_t *data) {
  if (sector >= fat::SECTORS) {
    memset(data, 0, fat::SECTOR);
    return;
  }
  const uint32_t at = START + sector * fat::SECTOR;
  const uint32_t base = at & ~(PAGE - 1);
  memcpy(data, base == pageAt ? page + (at - base) : (const uint8_t *)at, fat::SECTOR);
}

static void writeSector(uint32_t sector, const uint8_t *data) {
  if (sector >= fat::SECTORS) return;
  const uint32_t at = START + sector * fat::SECTOR;
  const uint32_t base = at & ~(PAGE - 1);
  if (base != pageAt) {
    flush();
    memcpy(page, (const void *)base, PAGE);
    pageAt = base;
  }
  memcpy(page + (at - base), data, fat::SECTOR);
}

// --- USB callbacks (from the USB task) -----------------------------------------

static int32_t onRead(uint32_t sector, void *data, uint32_t size) {
  xSemaphoreTake(lock, portMAX_DELAY);
  for (uint32_t i = 0; i < size / fat::SECTOR; i++) readSector(sector + i, (uint8_t *)data + i * fat::SECTOR);
  xSemaphoreGive(lock);
  return (int32_t)size;
}

static int32_t onWrite(uint32_t sector, uint8_t *data, uint32_t size) {
  xSemaphoreTake(lock, portMAX_DELAY);
  for (uint32_t i = 0; i < size / fat::SECTOR; i++) writeSector(sector + i, data + i * fat::SECTOR);
  lastWrite = millis();
  written = true;
  xSemaphoreGive(lock);
  return (int32_t)size;
}

static void onFlush() {}  // changed() does it, once the computer pauses

static bool onStartStop(uint8_t, bool start, bool eject) {
  if (eject) usbDisk.setUnitReady(start);  // ejected: gone until the next connection
  return true;
}

// --------------------------------------------------------------------------------

bool begin(const char *fileName, const char *text) {
  const uint32_t firmwareEnd = (uint32_t)&__etext + ((uint32_t)&__data_end__ - (uint32_t)&__data_start__);
  if (firmwareEnd + PAGE > START) return false;
  lock = xSemaphoreCreateMutex();
  if (!fat::isFormatted(readSector)) {
    fat::format(writeSector, "MORSE", fileName, text);
    flush();
  }
  usbDisk.setID("morse", "Config disk", "1.0");
  usbDisk.setCapacity(fat::SECTORS, fat::SECTOR);
  usbDisk.setReadWriteCallback(onRead, onWrite, onFlush);
  usbDisk.setStartStopCallback(onStartStop);
  usbDisk.setUnitReady(true);
  return usbDisk.begin();
}

bool changed() {
  if (!written || millis() - lastWrite < SETTLE_MS) return false;
  xSemaphoreTake(lock, portMAX_DELAY);
  written = false;
  flush();
  xSemaphoreGive(lock);
  return true;
}

int32_t readFile(const char *name, char *data, uint32_t size) {
  if (!lock) return fat::BAD_DISK;
  xSemaphoreTake(lock, portMAX_DELAY);
  const int32_t len = fat::readFile(readSector, name, data, size);
  xSemaphoreGive(lock);
  return len;
}

}  // namespace disk
