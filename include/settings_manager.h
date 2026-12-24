#pragma once

#include <Arduino.h>

struct RadioSettings {
  String lastStationName;
  String lastStationUrl;
  String lastStationState;
  uint8_t lastMode = 0;
};

bool settingsManagerInit();
bool settingsLoad(RadioSettings &settings);
bool settingsSave(const RadioSettings &settings);
