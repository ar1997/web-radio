#include "display.h"
#include "secrets.h"
#include "wifi_manager.h"
#include <Arduino.h>
#include <Audio.h>

// Raagam 64 kbps HLS stream
// const char *STREAM_URL =
const char *STREAM_URL = "https://d3r9rhourdc02u.cloudfront.net/assets/radio/"
                         "airbang04/air03664kbps.m3u8";
// const char *STREAM_URL = "http://stream1.cprnetwork.org/cpr3_lo";

// Audio library instance
Audio audio;

void setup() {
  Serial.begin(115200);
  delay(1000);

  displayInit();
  displayShowStartup();

  Serial.println("\nAkashavani Internet Radio");
  Serial.printf("Flash: %u bytes\n", ESP.getFlashChipSize());
  Serial.printf("PSRAM: %u bytes\n", ESP.getPsramSize());

  displayShowStatus("WIFI CONNECTING");
  wifiConnect(WIFI_SSID, WIFI_PASSWORD);
  displayShowStatus("WIFI CONNECTED");

  // Start audio only after Wi-Fi connects
  audio.setPinout(4, 5, 6);
  audio.setVolume(8);

  displayShowStatus("CONNECTING");
  Serial.println("Starting Raagam HLS stream...");
  audio.connecttohost(STREAM_URL);
}

void loop() { audio.loop(); }

// Audio library callbacks
void audio_info(const char *info) {
  Serial.print("Audio info: ");
  Serial.println(info);

  if (strstr(info, "Decoder has been initialized") != nullptr) {
    displayShowStatus("PLAYING");
  }
}

void audio_showstreamtitle(const char *info) {
  Serial.print("Stream title: ");
  Serial.println(info);
}

void audio_bitrate(const char *info) {
  Serial.print("Bitrate: ");
  Serial.println(info);
}

void audio_eof_stream(const char *info) {
  Serial.print("Stream ended: ");
  Serial.println(info);
}
