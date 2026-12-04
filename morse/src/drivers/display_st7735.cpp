#include "drivers/display.h"
#ifdef DISPLAY_ST7735
#include <Adafruit_ST7735.h>

static SPIClass spi(DISPLAY_SPI_BUS);
static Adafruit_ST7735 tft(&spi, TFT_CS, TFT_DC, TFT_RST);
static GFXcanvas16 buffer(DISPLAY_W, DISPLAY_H);
Adafruit_GFX &canvas = buffer;

void displayBegin() {
  spi.begin(DISPLAY_SCK, -1, DISPLAY_MOSI);
  tft.initR(INITR_MINI160x80);
  tft.setRotation(DISPLAY_ROTATION);
  tft.fillScreen(0);
}

void displayPush() { tft.drawRGBBitmap(0, 0, buffer.getBuffer(), DISPLAY_W, DISPLAY_H); }

void displayPushRect(int x, int y, int w, int h) {
  uint16_t *buf = buffer.getBuffer();
  tft.startWrite();
  tft.setAddrWindow(x, y, w, h);
  for (int r = 0; r < h; r++) tft.writePixels(buf + (y + r) * DISPLAY_W + x, w);
  tft.endWrite();
}

// The panel is BGR
uint16_t col(uint8_t r, uint8_t g, uint8_t b) { return tft.color565(b, g, r); }

#endif
