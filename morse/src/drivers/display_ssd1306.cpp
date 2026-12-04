#include "drivers/display.h"
#ifdef DISPLAY_SSD1306
#include <Adafruit_SSD1306.h>

static const uint32_t SPI_HZ = 8000000;

static SPIClass spi(DISPLAY_SPI_BUS);
static Adafruit_SSD1306 oled(DISPLAY_W, DISPLAY_H, &spi, OLED_DC, OLED_RST, OLED_CS, SPI_HZ);
Adafruit_GFX &canvas = oled;  // the driver keeps its own frame buffer

void displayBegin() {
  spi.begin(DISPLAY_SCK, -1, DISPLAY_MOSI);
  // Bus already started on our pins, so the driver mustn't start it again
  oled.begin(SSD1306_SWITCHCAPVCC, 0, true, false);
  oled.setRotation(DISPLAY_ROTATION);
  oled.clearDisplay();
  oled.display();
}

void displayPush() { oled.display(); }

// A whole frame is 1KB, about 1ms, so there's no need for a partial update
void displayPushRect(int, int, int, int) { oled.display(); }

uint16_t col(uint8_t r, uint8_t g, uint8_t b) {
  return max(r, max(g, b)) >= 128 ? SSD1306_WHITE : SSD1306_BLACK;
}

#endif
