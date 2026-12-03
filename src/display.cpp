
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

#define MAX_VOLUME 21

static Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_MOSI, TFT_SCLK, TFT_RST);

void displayInit() {
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.fillScreen(ST77XX_BLACK);
}

void displayShowStartup() {
  tft.fillScreen(ST77XX_BLACK);

  // Header
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(8, 8);
  tft.print("AKASHVANI");

  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(126, 8);
  tft.print("LIVE");

  tft.drawFastHLine(8, 25, 144, ST77XX_WHITE);

  // Station
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 37);
  tft.print("RAAGA");

  // Status label
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(8, 75);
  tft.print("STATUS:");

  displayShowStatus("STARTING");
  displayShowVolume(45);
}

void displayShowStatus(const char *status) {
  tft.fillRect(8, 88, 144, 12, ST77XX_BLACK);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(8, 90);
  tft.print(status);
}

void displayShowVolume(uint8_t percentage) {
  if (percentage > 100) {
    percentage = 100;
  }

  tft.fillRect(8, 106, 144, 16, ST77XX_BLACK);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(8, 106);

  tft.print("VOLUME: ");
  tft.print(percentage);
  tft.print("%");
}

void displayShowStation(const char *name) {
  // Restore the complete playback screen.
  displayShowStartup();

  // Replace the default station name.
  tft.fillRect(8, 32, 144, 32, ST77XX_BLACK);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 40);
  tft.print(name);
}

void displayShowSelection(const char *category, const char *station,
                          size_t index, size_t total) {
  tft.fillScreen(ST77XX_BLACK);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(8, 8);
  tft.print("SELECT STATION");

  tft.drawFastHLine(8, 23, 144, ST77XX_WHITE);

  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(8, 32);
  tft.print(category);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 55);

  String displayName = station;

  if (displayName.length() > 24) {
    displayName = displayName.substring(0, 21) + "...";
  }

  tft.print(displayName);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(8, 88);
  tft.printf("%u / %u", (unsigned)(index + 1), (unsigned)total);

  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(8, 108);
  tft.print("WAIT: PLAY");
}

void displayShowLocationSelection(const char *location, size_t index,
                                  size_t total) {
  tft.fillScreen(ST77XX_BLACK);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(8, 8);
  tft.print("SELECT LOCATION");

  tft.drawFastHLine(8, 23, 144, ST77XX_WHITE);

  tft.setTextSize(2);
  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(8, 48);
  tft.print(location);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(8, 88);
  tft.printf("%u / %u", (unsigned)(index + 1), (unsigned)total);

  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(8, 108);
  tft.print("CLICK: SELECT");
}
