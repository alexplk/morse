#include "display.h"
#include "pins.h"
#include "constants.h"

static SPIClass spi(FSPI);
static Adafruit_ST7735 tft(&spi, TFT_CS, TFT_DC, TFT_RST);
GFXcanvas16 canvas(160, 80);

void displayBegin() {
  spi.begin(SCK, MISO, MOSI);
  tft.initR(INITR_MINI160x80);
  tft.setRotation(DISPLAY_ROTATION);
  tft.fillScreen(0);
}

void displayPush() { tft.drawRGBBitmap(0, 0, canvas.getBuffer(), 160, 80); }

void displayPushRect(int x, int y, int w, int h) {
  uint16_t *buf = canvas.getBuffer();
  tft.startWrite();
  tft.setAddrWindow(x, y, w, h);
  for (int r = 0; r < h; r++) tft.writePixels(buf + (y + r) * 160 + x, w);
  tft.endWrite();
}

uint16_t col(uint8_t r, uint8_t g, uint8_t b) { return tft.color565(b, g, r); }
