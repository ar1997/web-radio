
#include "settings_manager.h"
#include "filesystem_lock.h"

#include <ArduinoJson.h>
#include <LittleFS.h>

static constexpr char SETTINGS_FILE[] = "/settings.json";
static constexpr char TEMP_FILE[] = "/settings.tmp";
static constexpr char BACKUP_FILE[] = "/settings.bak";

bool settingsManagerInit() {
  if (!filesystemLockInit()) {
    Serial.println("Settings: Filesystem mutex unavailable");
    return false;
  }

  filesystemLock();
  bool mounted = LittleFS.begin(false);
  filesystemUnlock();

  if (!mounted) {
    Serial.println("Settings: LittleFS mount failed");
    return false;
  }

  Serial.println("Settings: LittleFS mounted");
  return true;
}

bool settingsLoad(RadioSettings &settings) {
  filesystemLock();

  File file = LittleFS.open(SETTINGS_FILE, "r");

  if (!file) {
    filesystemUnlock();
    Serial.println("Settings: No saved station found");
    return false;
  }

  DynamicJsonDocument doc(512);
  DeserializationError error = deserializeJson(doc, file);

  file.close();
  filesystemUnlock();

  if (error) {
    Serial.printf("Settings: JSON parse failed: %s\n", error.c_str());
    return false;
  }

  settings.lastStationName = doc["last_station_name"] | "";
  settings.lastStationUrl = doc["last_station_url"] | "";
  settings.lastStationState = doc["last_station_state"] | "";
  settings.lastMode = doc["last_mode"] | 0;
  if (settings.lastMode > 1) {
    settings.lastMode = 0;
  }

  Serial.println("Settings: Last station loaded");
  return true;
}

bool settingsSave(const RadioSettings &settings) {
  DynamicJsonDocument doc(512);

  doc["last_station_name"] = settings.lastStationName;
  doc["last_station_url"] = settings.lastStationUrl;
  doc["last_station_state"] = settings.lastStationState;
  doc["last_mode"] = settings.lastMode;

  filesystemLock();

  File file = LittleFS.open(TEMP_FILE, "w");

  if (!file) {
    filesystemUnlock();
    Serial.println("Settings: Failed to create temporary file");
    return false;
  }

  if (serializeJson(doc, file) == 0) {
    file.close();
    LittleFS.remove(TEMP_FILE);
    filesystemUnlock();

    Serial.println("Settings: Failed to write JSON");
    return false;
  }

  file.close();

  bool hadOldFile = LittleFS.rename(SETTINGS_FILE, BACKUP_FILE);

  if (!LittleFS.rename(TEMP_FILE, SETTINGS_FILE)) {
    if (hadOldFile) {
      LittleFS.rename(BACKUP_FILE, SETTINGS_FILE);
    }

    LittleFS.remove(TEMP_FILE);
    filesystemUnlock();

    Serial.println("Settings: Could not install new settings");
    return false;
  }

  if (hadOldFile) {
    LittleFS.remove(BACKUP_FILE);
  }

  filesystemUnlock();

  Serial.println("Settings: Last station saved");
  return true;
}
