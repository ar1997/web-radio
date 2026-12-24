
#include "station_manager.h"
#include "filesystem_lock.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <vector>

static constexpr char CACHE_FILE[] = "/stations.json";
static constexpr char TEMP_FILE[] = "/stations.tmp";
static constexpr char BACKUP_FILE[] = "/stations.bak";

static constexpr char REMOTE_URL[] =
    "https://raw.githubusercontent.com/codito/akashvani/refs/heads/master/"
    "stations.json";

static constexpr uint32_t FETCH_TIMEOUT_MS = 10000;
static constexpr size_t JSON_CAPACITY = 160 * 1024;

static std::vector<Station> stations;
static std::vector<String> categories;

static SemaphoreHandle_t stationMutex = nullptr;

struct PsramAllocator {
  void *allocate(size_t size) {
    return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  }

  void deallocate(void *ptr) { heap_caps_free(ptr); }
};

using StationJsonDocument = BasicJsonDocument<PsramAllocator>;

struct ParsedStations {
  std::vector<Station> stations;
  std::vector<String> categories;
};

static bool fileExists(const char *path) {
  File root = LittleFS.open("/");
  if (!root || !root.isDirectory()) {
    return false;
  }

  File file = root.openNextFile();

  while (file) {
    String name = file.name();
    file.close();

    if (name == path || name == String(path).substring(1)) {
      root.close();
      return true;
    }

    file = root.openNextFile();
  }

  root.close();
  return false;
}

static void removeIfExists(const char *path) {
  if (fileExists(path)) {
    LittleFS.remove(path);
  }
}

// Parse a file into temporary data without modifying live station data.
static bool parseStationsFromFile(const char *path, ParsedStations &result) {
  filesystemLock();

  File file = LittleFS.open(path, "r");

  if (!file) {
    filesystemUnlock();
    Serial.printf("Stations: Cannot open %s\n", path);
    return false;
  }

  StationJsonDocument doc(JSON_CAPACITY);

  StaticJsonDocument<256> filter;
  filter[0]["name"] = true;
  filter[0]["stream_url"] = true;
  filter[0]["state"] = true;
  filter[0]["language"] = true;

  DeserializationError error =
      deserializeJson(doc, file, DeserializationOption::Filter(filter));

  file.close();
  filesystemUnlock();

  if (error) {
    Serial.printf("Stations: JSON error: %s\n", error.c_str());
    return false;
  }

  if (!doc.is<JsonArray>()) {
    Serial.println("Stations: JSON root is not an array");
    return false;
  }

  ParsedStations parsed;

  for (JsonObject item : doc.as<JsonArray>()) {
    const char *name = item["name"] | "";
    const char *url = item["stream_url"] | "";
    const char *state = item["state"] | "";
    const char *language = item["language"] | "";

    if (name[0] == '\0' || url[0] == '\0') {
      continue;
    }

    Station station;
    station.name = name;
    station.streamUrl = url;
    station.state = state;
    station.language = language;

    parsed.stations.push_back(station);

    bool categoryExists = false;

    for (const String &category : parsed.categories) {
      if (category == station.state) {
        categoryExists = true;
        break;
      }
    }

    if (!categoryExists) {
      parsed.categories.push_back(station.state);
    }
  }

  if (parsed.stations.empty()) {
    Serial.println("Stations: No valid stations found");
    return false;
  }

  result.stations.swap(parsed.stations);
  result.categories.swap(parsed.categories);

  return true;
}

// Replace live data atomically from the point of view of readers.
static void installStations(ParsedStations &parsed) {
  xSemaphoreTake(stationMutex, portMAX_DELAY);

  stations.swap(parsed.stations);
  categories.swap(parsed.categories);

  size_t count = stations.size();
  size_t categoryCount = categories.size();

  xSemaphoreGive(stationMutex);

  Serial.printf("Stations: Loaded %u stations in %u categories\n",
                (unsigned)count, (unsigned)categoryCount);
}

static bool loadStationsFromFile(const char *path) {
  ParsedStations parsed;

  if (!parseStationsFromFile(path, parsed)) {
    return false;
  }

  installStations(parsed);
  return true;
}

bool stationManagerInit() {
  stationMutex = xSemaphoreCreateMutex();

  if (stationMutex == nullptr) {
    Serial.println("Stations: Mutex creation failed");
    return false;
  }

  filesystemLock();

  // Recover the backup if a previous update was interrupted.
  if (!fileExists(CACHE_FILE) && fileExists(BACKUP_FILE)) {
    LittleFS.rename(BACKUP_FILE, CACHE_FILE);
  }

  removeIfExists(TEMP_FILE);

  filesystemUnlock();

  if (!loadStationsFromFile(CACHE_FILE)) {
    Serial.println("Stations: Starting with an empty cache");
  }
  return true;
}

bool stationRefresh() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Stations: Wi-Fi unavailable; using cache");
    return false;
  }

  Serial.println("Stations: Fetching remote station list");

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient https;

  https.setConnectTimeout(FETCH_TIMEOUT_MS);
  https.setTimeout(FETCH_TIMEOUT_MS);

  if (!https.begin(client, REMOTE_URL)) {
    Serial.println("Stations: HTTPS initialization failed");
    return false;
  }

  int httpCode = https.GET();

  if (httpCode != HTTP_CODE_OK) {
    Serial.printf("Stations: HTTP error %d\n", httpCode);
    https.end();
    return false;
  }

  // Protect the temporary file throughout the write.
  filesystemLock();

  File tempFile = LittleFS.open(TEMP_FILE, "w");

  if (!tempFile) {
    filesystemUnlock();
    Serial.println("Stations: Cannot create temporary cache");
    https.end();
    return false;
  }

  int bytesWritten = https.writeToStream(&tempFile);
  tempFile.close();

  filesystemUnlock();

  https.end();

  if (bytesWritten <= 0) {
    Serial.println("Stations: Download failed");

    filesystemLock();
    removeIfExists(TEMP_FILE);
    filesystemUnlock();

    return false;
  }

  Serial.printf("Stations: Downloaded %d bytes\n", bytesWritten);

  // Parse into temporary memory. Live data remains untouched.
  ParsedStations parsed;

  if (!parseStationsFromFile(TEMP_FILE, parsed)) {
    Serial.println("Stations: Invalid download; retaining old cache");

    filesystemLock();
    removeIfExists(TEMP_FILE);
    filesystemUnlock();

    return false;
  }

  // Back up and replace the cache as one protected transaction.
  filesystemLock();

  removeIfExists(BACKUP_FILE);

  bool hadCache = fileExists(CACHE_FILE);

  if (hadCache && !LittleFS.rename(CACHE_FILE, BACKUP_FILE)) {
    removeIfExists(TEMP_FILE);
    filesystemUnlock();

    Serial.println("Stations: Could not back up existing cache");
    return false;
  }

  if (!LittleFS.rename(TEMP_FILE, CACHE_FILE)) {
    if (hadCache) {
      LittleFS.rename(BACKUP_FILE, CACHE_FILE);
    }

    filesystemUnlock();

    Serial.println("Stations: Could not install new cache");
    return false;
  }

  removeIfExists(BACKUP_FILE);

  filesystemUnlock();

  // Install only after the new cache file is safely in place.
  installStations(parsed);

  Serial.println("Stations: Cache successfully updated");

  return true;
}

// --------------------------------------------------
// Thread-safe public getters
// --------------------------------------------------

size_t stationCount() {
  xSemaphoreTake(stationMutex, portMAX_DELAY);

  size_t count = stations.size();

  xSemaphoreGive(stationMutex);

  return count;
}

size_t stationCategoryCount() {
  xSemaphoreTake(stationMutex, portMAX_DELAY);

  size_t count = categories.size();

  xSemaphoreGive(stationMutex);

  return count;
}

String stationCategory(size_t index) {
  xSemaphoreTake(stationMutex, portMAX_DELAY);

  String result = "";

  if (index < categories.size()) {
    result = categories[index];
  }

  xSemaphoreGive(stationMutex);

  return result;
}

size_t stationCountInCategory(const String &category) {
  xSemaphoreTake(stationMutex, portMAX_DELAY);

  size_t count = 0;

  for (const Station &station : stations) {
    if (station.state == category) {
      count++;
    }
  }

  xSemaphoreGive(stationMutex);

  return count;
}

bool stationGet(size_t index, Station &station) {
  xSemaphoreTake(stationMutex, portMAX_DELAY);

  bool found = index < stations.size();

  if (found) {
    station = stations[index];
  }

  xSemaphoreGive(stationMutex);

  return found;
}

bool stationGetFromCategory(const String &category, size_t index,
                            Station &station) {
  xSemaphoreTake(stationMutex, portMAX_DELAY);

  size_t currentIndex = 0;
  bool found = false;

  for (const Station &candidate : stations) {
    if (candidate.state != category) {
      continue;
    }

    if (currentIndex == index) {
      station = candidate;
      found = true;
      break;
    }

    currentIndex++;
  }

  xSemaphoreGive(stationMutex);

  return found;
}
