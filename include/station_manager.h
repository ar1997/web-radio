
#pragma once

#include <Arduino.h>

struct Station {
  String name;
  String streamUrl;
  String state;
  String language;
};

bool stationManagerInit();
bool stationRefresh();

size_t stationCount();
size_t stationCategoryCount();

String stationCategory(size_t index);
size_t stationCountInCategory(const String &category);

bool stationGet(size_t index, Station &station);
bool stationGetFromCategory(const String &category, size_t index,
                            Station &station);
