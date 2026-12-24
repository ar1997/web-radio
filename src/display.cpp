
#include "display.h"
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <Arduino.h>
#include <SPI.h>

#define TFT_CS 10
#define TFT_DC 11
#define TFT_RST 12
#define TFT_MOSI 13
#define TFT_SCLK 14

static constexpr uint16_t AMBER = 0xFD20;
static constexpr uint16_t HOT_AMBER = 0xFEA0;
static constexpr uint16_t DIM_AMBER = 0x8240;

static Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_MOSI, TFT_SCLK, TFT_RST);

void displayInit() {
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.fillScreen(ST77XX_BLACK);
}

void displayShowStartup() {
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(AMBER);
  tft.setCursor(8, 4);
  tft.print("NOW PLAYING");
  tft.drawFastHLine(7, 13, 146, DIM_AMBER);
  displayShowVolume(40);
}

void displayShowVolume(uint8_t percentage) {
  if (percentage > 100) percentage = 100;
  tft.fillRect(8, 98, 144, 18, ST77XX_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(AMBER);
  tft.setCursor(8, 102);
  tft.printf("VOL %u%%", percentage);
  tft.drawRect(65, 102, 87, 9, DIM_AMBER);
  tft.fillRect(66, 103, (85 * percentage) / 100, 7, AMBER);
}

void displayShowStation(const char *name) {
  displayShowStartup();
  tft.fillRect(8, 20, 144, 50, ST77XX_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(HOT_AMBER);
  String title = name ? name : "";
  if (title.length() > 21) title = title.substring(0, 18) + "...";
  if (title.length() <= 15) tft.setTextSize(2);
  tft.setCursor(8, title.length() <= 15 ? 30 : 28);
  tft.print(title);
}

void displayShowSelection(const char *category, const char *station,
                          size_t index, size_t total) {
  tft.fillScreen(ST77XX_BLACK);

  tft.setTextSize(1);
  tft.setTextColor(AMBER);
  tft.setCursor(8, 8);
  tft.print("SELECT STATION");

  tft.drawFastHLine(8, 23, 144, DIM_AMBER);

  tft.setTextColor(HOT_AMBER);
  tft.setCursor(8, 32);
  tft.print(category);

  tft.setTextSize(1);
  tft.setTextColor(AMBER);
  tft.setCursor(8, 55);

  String displayName = station;

  if (displayName.length() > 24) {
    displayName = displayName.substring(0, 21) + "...";
  }

  tft.print(displayName);

  tft.setTextSize(1);
  tft.setTextColor(HOT_AMBER);
  tft.setCursor(8, 88);
  tft.printf("%u / %u", (unsigned)(index + 1), (unsigned)total);

  tft.setTextColor(AMBER);
  tft.setCursor(8, 108);
  tft.print("WAIT: PLAY");
}

void displayShowLocationSelection(const char *location, size_t index,
                                  size_t total) {
  tft.fillScreen(ST77XX_BLACK);

  tft.setTextSize(1);
  tft.setTextColor(AMBER);
  tft.setCursor(8, 8);
  tft.print("SELECT LOCATION");

  tft.drawFastHLine(8, 23, 144, DIM_AMBER);

  tft.setTextSize(2);
  tft.setTextColor(HOT_AMBER);
  tft.setCursor(8, 48);
  tft.print(location);

  tft.setTextSize(1);
  tft.setTextColor(HOT_AMBER);
  tft.setCursor(8, 88);
  tft.printf("%u / %u", (unsigned)(index + 1), (unsigned)total);

  tft.setTextColor(AMBER);
  tft.setCursor(8, 108);
  tft.print("CLICK: SELECT");
}

void displayShowModeSelection(uint8_t selectedMode) {
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(AMBER);
  tft.setCursor(8, 8);
  tft.print("SELECT MODE");
  tft.drawFastHLine(8, 23, 144, DIM_AMBER);

  tft.setTextColor(selectedMode == 0 ? HOT_AMBER : AMBER);
  tft.setCursor(8, 42);
  tft.print(selectedMode == 0 ? "> 1. SD MUSIC" : "  1. SD MUSIC");

  tft.setTextColor(selectedMode == 1 ? HOT_AMBER : AMBER);
  tft.setCursor(8, 62);
  tft.print(selectedMode == 1 ? "> 2. WEB RADIO" : "  2. WEB RADIO");

  tft.setTextColor(AMBER);
  tft.setCursor(8, 108);
  tft.print("CLICK: SELECT");
}
