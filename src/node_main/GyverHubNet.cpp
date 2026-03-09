#include <Arduino.h>
#include <WiFi.h>

#include <GyverHubSettings.h>
#include <GyverHubNet.h>

namespace {
constexpr uint8_t WIFI_STA_RETRY_COUNT = 2;
constexpr uint32_t WIFI_RETRY_GAP_MS = 500;
}

bool setupWiFi() {
  bool staConnected = false;

  if (GH_WIFI_SSID[0] != '\0') {
    for (uint8_t attempt = 0; attempt < WIFI_STA_RETRY_COUNT && !staConnected; attempt++) {
      WiFi.mode(WIFI_STA);
      WiFi.begin(GH_WIFI_SSID, GH_WIFI_PASS);

      uint32_t startMs = millis();
      while (WiFi.status() != WL_CONNECTED && millis() - startMs < GH_WIFI_CONNECT_TIMEOUT_MS) {
        delay(250);
        Serial.print('.');
      }
      Serial.println();

      staConnected = (WiFi.status() == WL_CONNECTED);
      if (!staConnected && (attempt + 1U) < WIFI_STA_RETRY_COUNT) {
        Serial.println("WiFi STA connect failed, retry...");
        WiFi.disconnect(true, true);
        delay(WIFI_RETRY_GAP_MS);
      }
    }
  }

  if (staConnected) {
    Serial.print("WiFi connected, IP: ");
    Serial.println(WiFi.localIP());
    return true;
  }

  WiFi.mode(WIFI_AP);
  bool apStarted = WiFi.softAP(GH_AP_SSID, GH_AP_PASS);
  if (apStarted) {
    Serial.print("AP mode, IP: ");
    Serial.println(WiFi.softAPIP());
  } else {
    Serial.println("Failed to start AP mode");
  }
  return apStarted;
}
