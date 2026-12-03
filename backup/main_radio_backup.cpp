
#include <Arduino.h>
#include <Audio.h>
#include <WiFi.h>

// Wi-Fi credentials
const char *WIFI_SSID = "vaazha24";
const char *WIFI_PASSWORD = "Tkhouse@2013";

// Raagam 64 kbps HLS stream
const char *STREAM_URL = "https://d3r9rhourdc02u.cloudfront.net/assets/radio/"
                         "airbang04/air03664kbps.m3u8";

// Audio library instance
Audio audio;

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\nAkashavani Internet Radio");
  Serial.printf("Flash: %u bytes\n", ESP.getFlashChipSize());
  Serial.printf("PSRAM: %u bytes\n", ESP.getPsramSize());

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWi-Fi connected!");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());

  // Initialize I2S pins for the future DAC connection.
  // No DAC is connected yet.
  audio.setPinout(4, 5, 6); // BCLK, LRC, DOUT

  audio.setVolume(8);

  Serial.println("Starting Raagam HLS stream...");
  audio.connecttohost(STREAM_URL);
}

void loop() { audio.loop(); }

// Audio library callbacks
void audio_info(const char *info) {
  Serial.print("Audio info: ");
  Serial.println(info);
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
