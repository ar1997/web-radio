
#pragma once
#include <Arduino.h>

void displayInit();
void displayShowStartup();
void displayShowVolume(uint8_t volume);

void displayShowStation(const char *name);
void displayShowSelection(const char *category, const char *station,
                          size_t index, size_t total);

void displayShowLocationSelection(const char *location, size_t index,
                                  size_t total);
void displayShowModeSelection(uint8_t selectedMode);
