#include "filesystem_lock.h"

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

static SemaphoreHandle_t fsMutex = nullptr;

bool filesystemLockInit() {
  if (fsMutex != nullptr) {
    return true;
  }

  fsMutex = xSemaphoreCreateMutex();

  if (fsMutex == nullptr) {
    Serial.println("Filesystem: Mutex creation failed");
    return false;
  }

  Serial.println("Filesystem: Mutex initialized");
  return true;
}

void filesystemLock() {
  if (fsMutex != nullptr) {
    xSemaphoreTake(fsMutex, portMAX_DELAY);
  }
}

void filesystemUnlock() {
  if (fsMutex != nullptr) {
    xSemaphoreGive(fsMutex);
  }
}
