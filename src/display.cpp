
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
  displayShowVolume(8);
}

void displayShowStatus(const char *status) {
  tft.fillRect(8, 88, 144, 12, ST77XX_BLACK);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(8, 90);
  tft.print(status);
}

void displayShowVolume(uint8_t volume) {
  if (volume > MAX_VOLUME) {
    volume = MAX_VOLUME;
  }

  // Volume text
  tft.fillRect(8, 106, 144, 10, ST77XX_BLACK);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(8, 106);
  tft.print("VOLUME: ");
  tft.print(volume);
  tft.print("/");
  tft.print(MAX_VOLUME);

  // Volume bar
  tft.drawRect(8, 119, 144, 6, ST77XX_WHITE);
  tft.fillRect(9, 120, 142, 4, ST77XX_BLACK);

  uint16_t barWidth = (volume * 142) / MAX_VOLUME;

  if (barWidth > 0) {
    tft.fillRect(9, 120, barWidth, 4, ST77XX_YELLOW);
  }
}
