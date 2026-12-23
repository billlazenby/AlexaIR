#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <WiFiManager.h>

#include "config.h"
#include "blaster.h"
#include "store.h"
#include "voice.h"
#include "webui.h"

static void connectWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.setAutoReconnect(true);

  if (WIFI_SSID[0] != '\0') {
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
  manager.setConfigPortalTimeout(180);
  if (!manager.autoConnect("AlexaIR")) {
    Serial.println("WiFi setup timed out, rebooting");
    delay(1000);
    ESP.restart();
  }
}

void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.println();
  Serial.println("AlexaIR");

  if (!storeBegin()) {
    Serial.println("LittleFS failed");
  }
  blasterBegin();
  connectWifi();
  Serial.print("IP ");
  Serial.println(WiFi.localIP());
  webuiBegin();
  voiceBegin();
}

void loop() {
  webuiPoll();
  voicePoll();
  blasterPoll();
}
