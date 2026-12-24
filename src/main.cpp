#include "display.h"
#include "rotary_encoder.h"
#include "serial_shell.h"
#include "secrets.h"
#include "settings_manager.h"
#include "station_manager.h"
#include "wifi_manager.h"
#include <Arduino.h>
#include <Audio.h>
#include <SD.h>
#include <SPI.h>
#include <algorithm>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <vector>

// Raagam 64 kbps HLS stream
// const char *STREAM_URL =
const char *STREAM_URL = "https://d3r9rhourdc02u.cloudfront.net/assets/radio/"
                         "airbang04/air03664kbps.m3u8";
// const char *STREAM_URL = "http://stream1.cprnetwork.org/cpr3_lo";

enum class AppMode : uint8_t { SD_MUSIC, WEB_RADIO };
enum class RadioMode { PLAYBACK, LOCATION_SELECT, STATION_SELECT, APP_MODE_SELECT };

static RadioMode radioMode = RadioMode::PLAYBACK;
static AppMode appMode = AppMode::SD_MUSIC;
static AppMode selectedAppMode = AppMode::SD_MUSIC;
static constexpr uint8_t SD_CS = 15, SD_SCK = 16, SD_MISO = 17, SD_MOSI = 18;
static SPIClass sdSPI(FSPI);
static std::vector<String> musicTracks;
static size_t musicTrackIndex = 0;
static bool sdReady = false, musicPaused = false;
static bool shuffleEnabled = true;
static volatile bool sdTrackEnded = false;
static bool stationRefreshAttempted = false, stationManagerReady = false;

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
static uint8_t volumeLevel = 8; // 40% startup

void updateVolume() {
  uint8_t percentage = (volumeLevel * 100) / MAX_VOLUME_LEVEL;

  // Map user volume levels (0–20) to audio library range (0–21)
  uint8_t audioVolume = (volumeLevel * 21 + 10) / 20;

  audio.setVolume(audioVolume);
  displayShowVolume(percentage);

  Serial.printf("Volume: %u%% (level %u/20)\n", percentage, volumeLevel);
}

static void stationRefreshTask(void *parameter);

static bool collectMusicFiles(fs::FS &filesystem, const String &path,
                              uint8_t depth) {
  if (depth > 5 || musicTracks.size() >= 512) {
    return false;
  }

  File dir = filesystem.open(path);
  if (!dir || !dir.isDirectory()) {
    return false;
  }

  File entry = dir.openNextFile();
  while (entry && musicTracks.size() < 512) {
    String name = entry.name();
    String fullPath = name.startsWith("/")
                          ? name
                          : (path == "/" ? "/" + name : path + "/" + name);
    bool isDir = entry.isDirectory();
    entry.close();
    if (isDir) collectMusicFiles(filesystem, fullPath, depth + 1);
    else {
      int dot = fullPath.lastIndexOf('.');
      String ext = dot < 0 ? "" : fullPath.substring(dot + 1);
      ext.toLowerCase();
      if (ext == "mp3" || ext == "wav" || ext == "flac" || ext == "aac" ||
          ext == "m4a" || ext == "ogg" || ext == "opus") {
        musicTracks.push_back(fullPath);
      }
    }
    entry = dir.openNextFile();
  }
  dir.close();
  return true;
}

static bool scanMusicCard() {
  musicTracks.clear();
  Serial.printf("SD: initializing SPI CS=%u SCK=%u MISO=%u MOSI=%u\n",
                SD_CS, SD_SCK, SD_MISO, SD_MOSI);
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  Serial.printf("SD: MISO idle level=%d\n", digitalRead(SD_MISO));
  sdReady = SD.begin(SD_CS, sdSPI, 4000000);
  Serial.printf("SD: begin %s\n", sdReady ? "succeeded" : "FAILED");
  if (!sdReady) return false;
  uint8_t cardType = SD.cardType();
  Serial.printf("SD: card type=%u size=%llu MB\n", cardType,
                SD.cardSize() / (1024ULL * 1024ULL));
  collectMusicFiles(SD, "/", 0);
  std::sort(musicTracks.begin(), musicTracks.end());
  Serial.printf("SD: found %u supported audio files\n",
                static_cast<unsigned>(musicTracks.size()));
  return !musicTracks.empty();
}

static void saveMode() {
  radioSettings.lastMode = static_cast<uint8_t>(appMode);
  if (settingsReady) settingsSave(radioSettings);
}

static void playMusicTrack(size_t index) {
  if (musicTracks.empty()) return;
  musicTrackIndex = index % musicTracks.size();
  String path = musicTracks[musicTrackIndex];
  currentStationName = path.substring(path.lastIndexOf('/') + 1);
  radioMode = RadioMode::PLAYBACK;
  musicPaused = false;
  audio.stopSong();
  sdTrackEnded = false;
  displayShowStation(currentStationName.c_str());
  audio.connecttoFS(SD, path.c_str());
}

static void startMusicMode() {
  Serial.println("Mode: starting SD music player");
  appMode = AppMode::SD_MUSIC;
  audio.stopSong();
  saveMode();
  if (!scanMusicCard()) {
    displayShowStation("SD MUSIC");
    return;
  }
  randomSeed(esp_random());
  musicTrackIndex = random(musicTracks.size());
  Serial.printf("SD: random start track %u/%u\n",
                static_cast<unsigned>(musicTrackIndex + 1),
                static_cast<unsigned>(musicTracks.size()));
  playMusicTrack(musicTrackIndex);
}

static void startRadioMode() {
  Serial.println("Mode: starting web radio");
  appMode = AppMode::WEB_RADIO;
  saveMode();
  displayShowStation(currentStationName.c_str());
  if (!wifiConnect(WIFI_SSID, WIFI_PASSWORD)) {
    return;
  }
  audio.stopSong();
  audio.connecttohost(currentStationUrl.c_str());
  if (stationManagerReady && !stationRefreshAttempted &&
      xTaskCreate(stationRefreshTask, "StationRefresh", 12288, nullptr, 1, nullptr) == pdPASS)
    stationRefreshAttempted = true;
}

static void chooseMode(int direction) {
  selectedAppMode = selectedAppMode == AppMode::SD_MUSIC ? AppMode::WEB_RADIO : AppMode::SD_MUSIC;
  displayShowModeSelection(static_cast<uint8_t>(selectedAppMode));
}

static void nextMusicTrack(int direction) {
  if (musicTracks.empty()) return;
  size_t count = musicTracks.size();
  if (direction > 0 && shuffleEnabled && count > 1) {
    size_t next;
    do {
      next = random(count);
    } while (next == musicTrackIndex);
    playMusicTrack(next);
  } else {
    playMusicTrack(direction > 0 ? (musicTrackIndex + 1) % count
                                : (musicTrackIndex + count - 1) % count);
  }
}

void playSelectedStation();

static void printShellHelp() {
  Serial.println("Commands: help | status | mode sd|radio | play | pause | resume | stop | next | previous | track N | shuffle on|off | volume N | list");
}

static void printShellStatus() {
  Serial.printf("Mode: %s; audio: %s; volume: %u/20; ",
                appMode == AppMode::SD_MUSIC ? "SD" : "radio",
                musicPaused ? "paused" : (audio.isRunning() ? "running" : "stopped"),
                volumeLevel);
  if (appMode == AppMode::SD_MUSIC && !musicTracks.empty())
    Serial.printf("track %u/%u: %s\n", static_cast<unsigned>(musicTrackIndex + 1),
                  static_cast<unsigned>(musicTracks.size()), currentStationName.c_str());
  else
    Serial.printf("station: %s\n", currentStationName.c_str());
}

static void radioTrack(int direction) {
  size_t count = stationCountInCategory(currentStationState);
  if (!count) {
    Serial.println("Radio: no stations in the current category");
    return;
  }
  size_t index = 0;
  Station station;
  for (size_t i = 0; i < count; ++i) {
    if (stationGetFromCategory(currentStationState, i, station) &&
        station.name == currentStationName) {
      index = i;
      break;
    }
  }
  index = direction > 0 ? (index + 1) % count : (index + count - 1) % count;
  selectedCategory = currentStationState;
  selectedStationIndex = index;
  playSelectedStation();
}

static bool parseShellNumber(const String &value, long minValue, long maxValue,
                             long &number) {
  if (!value.length()) return false;
  for (size_t i = 0; i < value.length(); ++i) {
    if (value[i] < '0' || value[i] > '9') {
      return false;
    }
  }
  number = value.toInt();
  return number >= minValue && number <= maxValue;
}

static void runShellCommand(char *line) {
  String command(line);
  command.trim();
  command.toLowerCase();
  if (!command.length()) return;
  if (command == "help") {
    printShellHelp();
    return;
  }
  if (command == "status") {
    printShellStatus();
    return;
  }
  if (command == "mode sd") {
    startMusicMode();
    return;
  }
  if (command == "mode radio") {
    startRadioMode();
    return;
  }
  if (command == "play") {
    if (appMode == AppMode::SD_MUSIC) {
      if (musicTracks.empty()) startMusicMode();
      else playMusicTrack(musicTrackIndex);
    } else {
      startRadioMode();
    }
    return;
  }
  if (command == "pause" || command == "resume") {
    bool shouldPause = command == "pause";
    if (shouldPause != musicPaused && (shouldPause ? audio.isRunning() : true)) {
      audio.pauseResume();
      musicPaused = shouldPause;
    }
    Serial.printf("Playback %s\n", musicPaused ? "paused" : "running");
    return;
  }
  if (command == "stop") {
    audio.stopSong();
    musicPaused = false;
    Serial.println("Playback stopped");
    return;
  }
  if (command == "next" || command == "previous") {
    int direction = command == "next" ? 1 : -1;
    if (appMode == AppMode::SD_MUSIC) {
      nextMusicTrack(direction);
    } else {
      radioTrack(direction);
    }
    return;
  }
  if (command == "list") {
    for (size_t i = 0; i < musicTracks.size(); ++i) {
      Serial.printf("%u: %s\n", static_cast<unsigned>(i + 1), musicTracks[i].c_str());
    }
    if (musicTracks.empty()) {
      Serial.println("No supported files scanned");
    }
    return;
  }
  int split = command.indexOf(' ');
  String verb = split < 0 ? command : command.substring(0, split);
  String value = split < 0 ? "" : command.substring(split + 1);
  value.trim();
  long number;
  if (verb == "shuffle" && (value == "on" || value == "off")) {
    shuffleEnabled = value == "on";
    Serial.printf("Shuffle %s\n", shuffleEnabled ? "on" : "off");
    return;
  }
  if (verb == "track" && parseShellNumber(value, 1, musicTracks.size(), number)) {
    appMode = AppMode::SD_MUSIC;
    playMusicTrack(number - 1);
    saveMode();
    return;
  }
  if (verb == "volume" && parseShellNumber(value, 0, MAX_VOLUME_LEVEL, number)) {
    volumeLevel = static_cast<uint8_t>(number);
    updateVolume();
    return;
  }
  Serial.println("Unknown command or invalid value; type help");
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
  audio.stopSong();
  audio.connecttohost(currentStationUrl.c_str());

  // Persist only the last played station.
  if (settingsReady) {
    radioSettings.lastMode = static_cast<uint8_t>(AppMode::WEB_RADIO);
    radioSettings.lastStationName = currentStationName;
    radioSettings.lastStationUrl = currentStationUrl;
    radioSettings.lastStationState = currentStationState;

    settingsSave(radioSettings);
  }
}

void exitStationSelection() {
  radioMode = RadioMode::PLAYBACK;

  displayShowStation(currentStationName.c_str());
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
}

static void cancelModeSelection() {
  radioMode = RadioMode::PLAYBACK;
  displayShowStation(currentStationName.c_str());
}

void onEncoderEvent(EncoderEvent event) {
  switch (event) {

  case EncoderEvent::ROTATE_CW:
    if (radioMode == RadioMode::APP_MODE_SELECT) {
      chooseMode(1);
    } else if (radioMode == RadioMode::LOCATION_SELECT) {
      changeLocation(1);
    } else if (radioMode == RadioMode::STATION_SELECT) {
      browseStation(1);
    } else if (volumeLevel < MAX_VOLUME_LEVEL) {
      volumeLevel++;
      updateVolume();
    }
    break;

  case EncoderEvent::ROTATE_CCW:
    if (radioMode == RadioMode::APP_MODE_SELECT) {
      chooseMode(-1);
    } else if (radioMode == RadioMode::LOCATION_SELECT) {
      changeLocation(-1);
    } else if (radioMode == RadioMode::STATION_SELECT) {
      browseStation(-1);
    } else if (volumeLevel > 0) {
      volumeLevel--;
      updateVolume();
    }
    break;

  case EncoderEvent::SINGLE_CLICK:
    if (radioMode == RadioMode::APP_MODE_SELECT) {
      if (selectedAppMode == AppMode::SD_MUSIC) startMusicMode();
      else startRadioMode();
    } else if (appMode == AppMode::SD_MUSIC && radioMode == RadioMode::PLAYBACK) {
      if (!musicTracks.empty()) {
        audio.pauseResume();
        musicPaused = !musicPaused;
      }
    } else if (radioMode == RadioMode::PLAYBACK) {
      enterStationSelection();
    } else if (radioMode == RadioMode::LOCATION_SELECT) {
      confirmLocationSelection();
    }
    break;

  case EncoderEvent::DOUBLE_CLICK:
    if (appMode == AppMode::SD_MUSIC && radioMode == RadioMode::PLAYBACK) nextMusicTrack(1);
    break;

  case EncoderEvent::TRIPLE_CLICK:
    selectedAppMode = appMode;
    radioMode = RadioMode::APP_MODE_SELECT;
    displayShowModeSelection(static_cast<uint8_t>(selectedAppMode));
    break;

  case EncoderEvent::LONG_PRESS:
    if (radioMode == RadioMode::APP_MODE_SELECT) {
      cancelModeSelection();
    } else if (appMode == AppMode::SD_MUSIC && radioMode == RadioMode::PLAYBACK) {
      nextMusicTrack(-1);
    } else if (radioMode == RadioMode::PLAYBACK) {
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
  printShellHelp();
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

  // ----------------------------------
  // 3. Load cached station list
  // ----------------------------------

  if (settingsReady && stationManagerInit()) {
    stationManagerReady = true;
    Serial.printf("Stations available: %u\n", (unsigned)stationCount());
  } else {
    Serial.println("Stations: Skipped because LittleFS is unavailable");
  }

  // ----------------------------------
  // Initialize audio and restore selected mode.
  // ----------------------------------

  audio.setPinout(4, 5, 6);

  audio.setVolume((volumeLevel * 21 + 10) / 20);
  displayShowVolume((volumeLevel * 100) / MAX_VOLUME_LEVEL);

  appMode = radioSettings.lastMode == static_cast<uint8_t>(AppMode::WEB_RADIO)
                ? AppMode::WEB_RADIO : AppMode::SD_MUSIC;
  Serial.printf("Mode: restored %s (saved value %u)\n",
                appMode == AppMode::WEB_RADIO ? "web radio" : "SD music",
                radioSettings.lastMode);
  if (appMode == AppMode::WEB_RADIO) startRadioMode();
  else startMusicMode();
}

void loop() {
  audio.loop();
  serialShellUpdate(runShellCommand);
  if (sdTrackEnded) {
    sdTrackEnded = false;
    if (appMode == AppMode::SD_MUSIC) {
      Serial.println("SD: track ended; advancing");
      nextMusicTrack(1);
    }
  }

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

void audio_eof_mp3(const char *info) {
  Serial.print("SD file ended: ");
  Serial.println(info);
  if (appMode == AppMode::SD_MUSIC) sdTrackEnded = true;
}
