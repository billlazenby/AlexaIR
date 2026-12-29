#include "display.h"

#if defined(ESP8266)

void displayBegin() {}
void displayPoll() {}
void displayNote(const char* line) { (void)line; }

#else

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include <WiFi.h>

#include "pins.h"
#include "voice.h"

static constexpr uint8_t kWidth = 128;
static constexpr uint8_t kHeight = 64;
static constexpr uint8_t kAddress = 0x3C;

static Adafruit_SSD1306 screen(kWidth, kHeight, &Wire, -1);
static bool ready = false;
static char lastLine[22] = "idle";
static char shown[96] = "";

static void draw(const char* wifiLine, const char* ipLine, const char* sinricLine) {
  screen.clearDisplay();
  screen.setTextColor(SSD1306_WHITE);
  screen.setTextSize(2);
  screen.setCursor(0, 0);
  screen.print("AlexaIR");
  screen.setTextSize(1);
  screen.setCursor(0, 20);
  screen.print(wifiLine);
  screen.setCursor(0, 32);
  screen.print(ipLine);
  screen.setCursor(0, 44);
  screen.print(sinricLine);
  screen.setCursor(0, 56);
  screen.print(lastLine);
  screen.display();
}

void displayBegin() {
  Wire.setPins(kOledSdaPin, kOledSclPin);
  if (!screen.begin(SSD1306_SWITCHCAPVCC, kAddress)) {
    Serial.printf("OLED not found on %s/%s\n", kOledSdaLabel, kOledSclLabel);
    return;
  }
  ready = true;
  draw("WiFi ...", "", "Sinric ...");
  Serial.printf("OLED on SDA %s SCL %s\n", kOledSdaLabel, kOledSclLabel);
}

void displayNote(const char* line) {
  if (!line || !line[0]) return;
  strncpy(lastLine, line, sizeof(lastLine) - 1);
  lastLine[sizeof(lastLine) - 1] = '\0';
  shown[0] = '\0';
}

void displayPoll() {
  if (!ready) return;
  static uint32_t lastDraw = 0;
  if (millis() - lastDraw < 500) return;
  lastDraw = millis();

  char wifiLine[22];
  char ipLine[22];
  char sinricLine[22];
  if (WiFi.status() == WL_CONNECTED) {
    strncpy(wifiLine, "WiFi up", sizeof(wifiLine));
    strncpy(ipLine, WiFi.localIP().toString().c_str(), sizeof(ipLine) - 1);
    ipLine[sizeof(ipLine) - 1] = '\0';
  } else {
    strncpy(wifiLine, "WiFi down", sizeof(wifiLine));
    ipLine[0] = '\0';
  }
  if (!voiceEnabled()) strncpy(sinricLine, "Sinric off", sizeof(sinricLine));
  else strncpy(sinricLine, voiceConnected() ? "Sinric up" : "Sinric down", sizeof(sinricLine));

  char next[96];
  snprintf(next, sizeof(next), "%s|%s|%s|%s", wifiLine, ipLine, sinricLine, lastLine);
  if (strcmp(shown, next) == 0) return;
  strncpy(shown, next, sizeof(shown) - 1);
  shown[sizeof(shown) - 1] = '\0';
  draw(wifiLine, ipLine, sinricLine);
}

#endif
