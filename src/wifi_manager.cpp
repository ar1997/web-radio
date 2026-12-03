
#include "wifi_manager.h"
#include <Arduino.h>
#include <WiFi.h>

bool wifiConnect(const char *ssid, const char *password) {
  WiFi.mode(WIFI_STA);

  while (WiFi.status() != WL_CONNECTED) {
    Serial.println("Connecting to Wi-Fi...");

    WiFi.begin(ssid, password);

    unsigned long wifiStart = millis();

    while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < 20000) {
      delay(500);
      Serial.print(".");
    }

    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("\nWi-Fi connected!");
      Serial.print("IP: ");
      Serial.println(WiFi.localIP());
      return true;
    }

    Serial.println("\nWi-Fi failed. Retrying in 5 seconds...");
    WiFi.disconnect();
    delay(5000);
  }

  return true;
}
