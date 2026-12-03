#include "display.h"
#include "rotary_encoder.h"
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

// User-facing volume: 0–20
static constexpr uint8_t MAX_VOLUME_LEVEL = 20;
static uint8_t volumeLevel = 9; // 45% startup

void updateVolume() {
    uint8_t percentage = (volumeLevel * 100) / MAX_VOLUME_LEVEL;

    // Map user volume levels (0–20) to audio library range (0–21)
    uint8_t audioVolume = (volumeLevel * 21 + 10) / 20;

    audio.setVolume(audioVolume);
    displayShowVolume(percentage);

    Serial.printf("Volume: %u%% (level %u/20)\n",
                  percentage, volumeLevel);
}

// separate encoder event handler for rotary switch
void onEncoderEvent(EncoderEvent event) {
  switch (event) {
  	case EncoderEvent::ROTATE_CW:
  	    if (volumeLevel < MAX_VOLUME_LEVEL) {
  	        volumeLevel++;
  	        updateVolume();
  	    }
  	    break;
  	
  	case EncoderEvent::ROTATE_CCW:
  	    if (volumeLevel > 0) {
  	        volumeLevel--;
  	        updateVolume();
  	    }
  	    break;
  	
  	case EncoderEvent::SINGLE_CLICK:
  	  Serial.println("Encoder: Single click");
  	  break;

  	case EncoderEvent::DOUBLE_CLICK:
  	  Serial.println("Encoder: Double click");
  	  break;

  	case EncoderEvent::LONG_PRESS:
  	  Serial.println("Encoder: Long press");
  	  break;

  	case EncoderEvent::VERY_LONG_PRESS:
  	  Serial.println("Encoder: Very long press");
  	  break;
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  displayInit();
  displayShowStartup();

  rotaryEncoderInit();

  Serial.println("\nAkashavani Internet Radio");
  Serial.printf("Flash: %u bytes\n", ESP.getFlashChipSize());
  Serial.printf("PSRAM: %u bytes\n", ESP.getPsramSize());

  displayShowStatus("WIFI CONNECTING");
  wifiConnect(WIFI_SSID, WIFI_PASSWORD);
  displayShowStatus("WIFI CONNECTED");

  // Start audio only after Wi-Fi connects
  audio.setPinout(4, 5, 6);
  updateVolume();

  displayShowStatus("CONNECTING");
  Serial.println("Starting Raagam HLS stream...");
  audio.connecttohost(STREAM_URL);
}

void loop() {
  audio.loop();
  rotaryEncoderUpdate(onEncoderEvent);
}

// Audio library callbacks
void audio_info(const char *info) {
  if (info == nullptr)
    return;

  // Suppress HLS playlist and segment request messages
  if (strstr(info, "new request") != nullptr) {
    return;
  }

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
