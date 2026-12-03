#pragma once

#include <Arduino.h>

struct RadioSettings {
  String lastStationName;
  String lastStationUrl;
  String lastStationState;
};

bool settingsManagerInit();
bool settingsLoad(RadioSettings &settings);
bool settingsSave(const RadioSettings &settings);
