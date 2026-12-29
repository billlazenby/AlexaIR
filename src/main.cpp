#include <Arduino.h>
#if defined(ESP8266)
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif
#include <WiFiManager.h>

#include "config.h"
#include "blaster.h"
#include "display.h"
#include "store.h"
#include "voice.h"
#include "webui.h"

static void startSerial() {
  Serial.begin(115200);
#if !defined(ESP8266)
  // USB serial blocks forever if this is left at the default and the monitor is closed.
  Serial.setTxTimeoutMs(0);
  uint32_t started = millis();
  while (!Serial && millis() - started < 1500) delay(10);
#endif
  Serial.println();
  Serial.println("AlexaIR");
}

static void connectWifi() {
#if defined(ESP8266)
  WiFi.mode(WIFI_STA);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
#else
  WiFi.setSleep(false);
#endif
  WiFi.setAutoReconnect(true);

  if (WIFI_SSID[0] != '\0') {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.print("WiFi");
    while (WiFi.status() != WL_CONNECTED) {
      delay(250);
      Serial.print(".");
    }
    Serial.println();
    return;
  }

  WiFiManager manager;
  manager.setConnectTimeout(20);
  manager.setConfigPortalTimeout(0);
  Serial.println("Connecting to saved WiFi, or starting AlexaIR");
  if (!manager.autoConnect("AlexaIR")) {
    Serial.println("WiFi setup failed, rebooting");
    delay(1000);
    ESP.restart();
  }
}

void setup() {
  startSerial();
  displayBegin();
  connectWifi();
  Serial.print("IP ");
  Serial.println(WiFi.localIP());

  if (!storeBegin()) {
    Serial.println("LittleFS failed");
  }
  blasterBegin();
  webuiBegin();
  voiceBegin();
}

void loop() {
  webuiPoll();
  voicePoll();
  blasterPoll();
  displayPoll();
#if !defined(ESP8266)
  static uint32_t lastBeat = 0;
  if (millis() - lastBeat > 5000) {
    lastBeat = millis();
    Serial.print("WiFi ");
    Serial.print(WiFi.status() == WL_CONNECTED ? "up " : "down ");
    Serial.println(WiFi.localIP());
  }
#endif
}
