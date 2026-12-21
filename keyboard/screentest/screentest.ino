// Screen test for the 1.69" 240 × 280 TFT (ST7789) on the keyboard board.
// Shows red, green, blue and white full screen, then a test card: an outline
// along the edges with rounded corners, labels in each corner, and the frame
// rate of a full-screen fill. Serial prints what it is showing.
//
// Wiring (README, Screen): SCL 031, SDA 029, RES 002, DC 115, CS 113, BLK 111,
// VCC to VCC (switched on by P0.13), GND to GND.

#include <Adafruit_TinyUSB.h>  // USB serial
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>

static constexpr uint8_t P0(uint8_t n) { return n; }
static constexpr uint8_t P1(uint8_t n) { return 32 + n; }

static const uint8_t PIN_VCC_ON = P0(13);
static const uint8_t PIN_LED = P0(15);
static const uint8_t PIN_SCK = P0(31);
static const uint8_t PIN_MOSI = P0(29);
static const uint8_t PIN_MISO = P1(6);  // not wired: the screen only listens
static const uint8_t PIN_RST = P0(2);
static const uint8_t PIN_DC = P1(15);
static const uint8_t PIN_CS = P1(13);
static const uint8_t PIN_BLK = P1(11);

static const uint16_t WIDTH = 240, HEIGHT = 280;
// Corner radius of the glass, roughly; the test card shows how much is cut off.
static const uint8_t CORNER = 40;

// The nRF52840's 32 MHz SPI block, on the screen's pins.
static SPIClass screenSpi(NRF_SPIM3, PIN_MISO, PIN_SCK, PIN_MOSI);
static Adafruit_ST7789 tft(&screenSpi, PIN_CS, PIN_DC, PIN_RST);

static void fill(uint16_t color, const char *name) {
  Serial.printf("fill %s\n", name);
  tft.fillScreen(color);
  delay(700);
}

static void testCard() {
  tft.fillScreen(ST77XX_BLACK);
  // Square edge, 1 px in: the corners of this square are hidden by the glass.
  tft.drawRect(0, 0, WIDTH, HEIGHT, ST77XX_RED);
  // Rounded outline: should be fully visible if CORNER matches the glass.
  tft.drawRoundRect(2, 2, WIDTH - 4, HEIGHT - 4, CORNER, ST77XX_GREEN);

  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(CORNER / 2 + 4, CORNER / 2 + 4);
  tft.print("TL");
  tft.setCursor(WIDTH - CORNER / 2 - 28, CORNER / 2 + 4);
  tft.print("TR");
  tft.setCursor(CORNER / 2 + 4, HEIGHT - CORNER / 2 - 20);
  tft.print("BL");
  tft.setCursor(WIDTH - CORNER / 2 - 28, HEIGHT - CORNER / 2 - 20);
  tft.print("BR");

  tft.setTextSize(3);
  tft.setCursor(48, 110);
  tft.print("240x280");
  tft.setTextSize(2);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(60, 150);
  tft.print("- . - .");
}

void setup() {
  pinMode(PIN_VCC_ON, OUTPUT);
  digitalWrite(PIN_VCC_ON, HIGH);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BLK, OUTPUT);
  digitalWrite(PIN_BLK, HIGH);
  Serial.begin(115200);
  delay(50);  // let VCC settle

  // The library only starts the board's own SPI ports, not a custom one. Without
  // this nothing reaches the pins and the screen stays black.
  screenSpi.begin();
  tft.init(WIDTH, HEIGHT);
  tft.setSPISpeed(32000000);
  tft.setRotation(2);  // upright on this module
}

void loop() {
  digitalWrite(PIN_LED, HIGH);
  fill(ST77XX_RED, "red");
  fill(ST77XX_GREEN, "green");
  fill(ST77XX_BLUE, "blue");
  fill(ST77XX_WHITE, "white");

  const uint32_t t0 = millis();
  for (uint8_t i = 0; i < 10; i++) tft.fillScreen(i & 1 ? ST77XX_BLACK : ST77XX_WHITE);
  const uint32_t ms = millis() - t0;
  Serial.printf("10 full-screen fills: %lu ms (%.1f fps)\n", (unsigned long)ms, 10000.0f / ms);

  Serial.println("test card");
  testCard();
  digitalWrite(PIN_LED, LOW);
  delay(5000);

  // The trainer's direction: landscape, turned 90 degrees counter-clockwise.
  Serial.println("landscape card");
  tft.setRotation(1);
  tft.fillScreen(ST77XX_BLACK);
  tft.drawRoundRect(0, 0, HEIGHT, WIDTH, CORNER, ST77XX_GREEN);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(3);
  tft.setCursor(59, 90);
  tft.print("LANDSCAPE");
  tft.setTextSize(2);
  tft.setCursor(80, 130);
  tft.print("this way up");
  delay(5000);
  tft.setRotation(2);
}
