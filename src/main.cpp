#include "display.h"
#include "rotary_encoder.h"
#include "secrets.h"
#include "settings_manager.h"
#include "station_manager.h"
#include "wifi_manager.h"
#include <Arduino.h>
#include <Audio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// Raagam 64 kbps HLS stream
// const char *STREAM_URL =
const char *STREAM_URL = "https://d3r9rhourdc02u.cloudfront.net/assets/radio/"
                         "airbang04/air03664kbps.m3u8";
// const char *STREAM_URL = "http://stream1.cprnetwork.org/cpr3_lo";

enum class RadioMode { PLAYBACK, LOCATION_SELECT, STATION_SELECT };

static RadioMode radioMode = RadioMode::PLAYBACK;

static size_t selectedCategoryIndex = 0;
static size_t selectedStationIndex = 0;

static String selectedCategory;
static Station selectedStation;

static uint32_t lastSelectionActivity = 0;
static constexpr uint32_t SELECTION_TIMEOUT_MS = 2000;

// Audio library instance
Audio audio;

static RadioSettings radioSettings;
static String currentStationName = "Raagam";
static String currentStationUrl = STREAM_URL;
static String currentStationState = "NATIONAL";

static bool settingsReady = false;

// User-facing volume: 0–20
static constexpr uint8_t MAX_VOLUME_LEVEL = 20;
static uint8_t volumeLevel = 9; // 45% startup

void updateVolume() {
  uint8_t percentage = (volumeLevel * 100) / MAX_VOLUME_LEVEL;

  // Map user volume levels (0–20) to audio library range (0–21)
  uint8_t audioVolume = (volumeLevel * 21 + 10) / 20;

  audio.setVolume(audioVolume);
  displayShowVolume(percentage);

  Serial.printf("Volume: %u%% (level %u/20)\n", percentage, volumeLevel);
}

void showSelectedStation() {
  size_t total = stationCountInCategory(selectedCategory);

  if (total == 0) {
    return;
  }

  if (!stationGetFromCategory(selectedCategory, selectedStationIndex,
                              selectedStation)) {
    return;
  }

  displayShowSelection(selectedCategory.c_str(), selectedStation.name.c_str(),
                       selectedStationIndex, total);
}

void enterStationSelection() {
  size_t categoryCount = stationCategoryCount();

  if (categoryCount == 0) {
    displayShowStatus("NO STATIONS");
    return;
  }

  // Start with the currently playing category, if available.
  selectedCategoryIndex = 0;

  for (size_t i = 0; i < categoryCount; i++) {
    if (stationCategory(i) == currentStationState) {
      selectedCategoryIndex = i;
      break;
    }
  }

  selectedCategory = stationCategory(selectedCategoryIndex);
  selectedStationIndex = 0;

  // Highlight the currently playing station.
  size_t total = stationCountInCategory(selectedCategory);

  for (size_t i = 0; i < total; i++) {
    Station candidate;

    if (stationGetFromCategory(selectedCategory, i, candidate) &&
        candidate.name == currentStationName) {
      selectedStationIndex = i;
      break;
    }
  }

  radioMode = RadioMode::STATION_SELECT;
  lastSelectionActivity = millis();

  showSelectedStation();
}

void changeStationCategory(int direction) {
  size_t count = stationCategoryCount();

  if (count == 0) {
    return;
  }

  if (direction > 0) {
    selectedCategoryIndex = (selectedCategoryIndex + 1) % count;
  } else {
    selectedCategoryIndex = (selectedCategoryIndex + count - 1) % count;
  }

  selectedCategory = stationCategory(selectedCategoryIndex);
  selectedStationIndex = 0;

  lastSelectionActivity = millis();

  showSelectedStation();
}

void browseStation(int direction) {
  size_t total = stationCountInCategory(selectedCategory);

  if (total == 0) {
    return;
  }

  if (direction > 0) {
    selectedStationIndex = (selectedStationIndex + 1) % total;
  } else {
    selectedStationIndex = (selectedStationIndex + total - 1) % total;
  }

  lastSelectionActivity = millis();

  showSelectedStation();
}

void playSelectedStation() {
  if (!stationGetFromCategory(selectedCategory, selectedStationIndex,
                              selectedStation)) {
    return;
  }

  currentStationName = selectedStation.name;
  currentStationUrl = selectedStation.streamUrl;
  currentStationState = selectedStation.state;

  radioMode = RadioMode::PLAYBACK;

  Serial.printf("Playing station: %s\n", currentStationName.c_str());

  displayShowStation(currentStationName.c_str());
  displayShowStatus("CONNECTING");

  audio.stopSong();
  audio.connecttohost(currentStationUrl.c_str());

  // Persist only the last played station.
  if (settingsReady) {
    radioSettings.lastStationName = currentStationName;
    radioSettings.lastStationUrl = currentStationUrl;
    radioSettings.lastStationState = currentStationState;

    settingsSave(radioSettings);
  }
}

void exitStationSelection() {
  radioMode = RadioMode::PLAYBACK;

  displayShowStation(currentStationName.c_str());
  displayShowStatus("PLAYBACK");
}

void showSelectedLocation() {
  size_t total = stationCategoryCount();

  if (total == 0) {
    return;
  }

  selectedCategory = stationCategory(selectedCategoryIndex);

  displayShowLocationSelection(selectedCategory.c_str(), selectedCategoryIndex,
                               total);
}

void enterLocationSelection() {
  size_t count = stationCategoryCount();

  if (count == 0) {
    displayShowStatus("NO LOCATIONS");
    return;
  }

  // Start with the currently playing location.
  selectedCategoryIndex = 0;

  for (size_t i = 0; i < count; i++) {
    if (stationCategory(i) == currentStationState) {
      selectedCategoryIndex = i;
      break;
    }
  }

  radioMode = RadioMode::LOCATION_SELECT;
  showSelectedLocation();
}

void changeLocation(int direction) {
  size_t count = stationCategoryCount();

  if (count == 0) {
    return;
  }

  if (direction > 0) {
    selectedCategoryIndex = (selectedCategoryIndex + 1) % count;
  } else {
    selectedCategoryIndex = (selectedCategoryIndex + count - 1) % count;
  }

  showSelectedLocation();
}

void confirmLocationSelection() {
  size_t count = stationCategoryCount();

  if (count == 0 || selectedCategoryIndex >= count) {
    return;
  }

  selectedCategory = stationCategory(selectedCategoryIndex);
  selectedStationIndex = 0;

  radioMode = RadioMode::STATION_SELECT;
  lastSelectionActivity = millis();

  showSelectedStation();
}

void cancelLocationSelection() {
  radioMode = RadioMode::PLAYBACK;

  displayShowStation(currentStationName.c_str());
  displayShowStatus("PLAYBACK");
}

void onEncoderEvent(EncoderEvent event) {
  switch (event) {

  case EncoderEvent::ROTATE_CW:
    if (radioMode == RadioMode::LOCATION_SELECT) {
      changeLocation(1);
    } else if (radioMode == RadioMode::STATION_SELECT) {
      browseStation(1);
    } else if (volumeLevel < MAX_VOLUME_LEVEL) {
      volumeLevel++;
      updateVolume();
    }
    break;

  case EncoderEvent::ROTATE_CCW:
    if (radioMode == RadioMode::LOCATION_SELECT) {
      changeLocation(-1);
    } else if (radioMode == RadioMode::STATION_SELECT) {
      browseStation(-1);
    } else if (volumeLevel > 0) {
      volumeLevel--;
      updateVolume();
    }
    break;

  case EncoderEvent::SINGLE_CLICK:
    if (radioMode == RadioMode::PLAYBACK) {
      enterStationSelection();
    } else if (radioMode == RadioMode::LOCATION_SELECT) {
      confirmLocationSelection();
    }
    break;

  case EncoderEvent::DOUBLE_CLICK:
    // Reserved for future functionality.
    break;

  case EncoderEvent::LONG_PRESS:
    if (radioMode == RadioMode::PLAYBACK) {
      enterLocationSelection();
    } else if (radioMode == RadioMode::LOCATION_SELECT) {
      cancelLocationSelection();
    } else if (radioMode == RadioMode::STATION_SELECT) {
      exitStationSelection();
    }
    break;

  case EncoderEvent::VERY_LONG_PRESS:
    break;
  }
}

void stationRefreshTask(void *parameter) {
  Serial.println("Background: Starting station refresh");

  bool success = stationRefresh();

  Serial.println(success
                     ? "Background: Station refresh completed"
                     : "Background: Refresh failed; retaining cached stations");

  vTaskDelete(nullptr);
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

  // ----------------------------------
  // 1. Mount filesystem
  // ----------------------------------

  if (!settingsManagerInit()) {
    Serial.println("ERROR: LittleFS unavailable");
  } else {
    settingsReady = true;
  }

  // ----------------------------------
  // 2. Restore saved settings
  // ----------------------------------

  if (settingsReady && settingsLoad(radioSettings)) {
    if (radioSettings.lastStationUrl.length() > 0) {
      currentStationName = radioSettings.lastStationName;
      currentStationUrl = radioSettings.lastStationUrl;
      currentStationState = radioSettings.lastStationState;

      Serial.printf("Restored station: %s\n", currentStationName.c_str());
    }
  }

  displayShowStation(currentStationName.c_str());

  // ----------------------------------
  // 3. Load cached station list
  // ----------------------------------

  if (!stationManagerInit()) {
    Serial.println("Stations: Cache unavailable");
  } else {
    Serial.printf("Stations available: %u\n", (unsigned)stationCount());
  }

  // ----------------------------------
  // 4. Connect Wi-Fi
  // ----------------------------------

  displayShowStatus("WIFI CONNECTING");

  wifiConnect(WIFI_SSID, WIFI_PASSWORD);

  displayShowStatus("WIFI CONNECTED");

  // ----------------------------------
  // 5. Initialize audio
  // ----------------------------------

  audio.setPinout(4, 5, 6);

  audio.setVolume((volumeLevel * 21 + 10) / 20);
  displayShowVolume((volumeLevel * 100) / MAX_VOLUME_LEVEL);

  // ----------------------------------
  // 6. Start playback immediately
  // ----------------------------------

  displayShowStatus("CONNECTING");

  Serial.printf("Starting station: %s\n", currentStationName.c_str());

  audio.connecttohost(currentStationUrl.c_str());

  // ----------------------------------
  // 7. Persist initial settings
  // ----------------------------------

  if (settingsReady) {
    radioSettings.lastStationName = currentStationName;
    radioSettings.lastStationUrl = currentStationUrl;
    radioSettings.lastStationState = currentStationState;

    settingsSave(radioSettings);
  }

  // ----------------------------------
  // 8. Refresh station list in background
  // ----------------------------------

  BaseType_t taskCreated = xTaskCreate(stationRefreshTask, "StationRefresh",
                                       12288, nullptr, 1, nullptr);

  if (taskCreated != pdPASS) {
    Serial.println("ERROR: Could not create refresh task");
  } else {
    Serial.println("Background: Station refresh task started");
  }
}

void loop() {
  audio.loop();

  rotaryEncoderUpdate(onEncoderEvent);

  // Automatically play the highlighted station after 2 seconds.
  if (radioMode == RadioMode::STATION_SELECT &&
      millis() - lastSelectionActivity >= SELECTION_TIMEOUT_MS) {
    playSelectedStation();
  }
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
    if (radioMode == RadioMode::PLAYBACK) {
      displayShowStatus("PLAYING");
    }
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
