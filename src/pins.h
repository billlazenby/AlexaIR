#pragma once

#include <Arduino.h>

#if defined(ESP8266)
// Wemos D1 mini silkscreen: D2 = GPIO4, D5 = GPIO14.
constexpr uint8_t kIrSendPin = 4;
constexpr uint8_t kIrRecvPin = 14;
constexpr const char* kIrSendLabel = "D2";
constexpr const char* kIrRecvLabel = "D5";
#else
// Seeed XIAO ESP32S3 silkscreen: D0 = GPIO1, D1 = GPIO2.
// D6/D7 are the USB serial pins. D2/GPIO3 is a strapping pin.
constexpr uint8_t kIrSendPin = 1;
constexpr uint8_t kIrRecvPin = 2;
constexpr const char* kIrSendLabel = "D0";
constexpr const char* kIrRecvLabel = "D1";
// SSD1306 I2C. These are the board's default SDA/SCL pins.
constexpr uint8_t kOledSdaPin = 5;
constexpr uint8_t kOledSclPin = 6;
constexpr const char* kOledSdaLabel = "D4";
constexpr const char* kOledSclLabel = "D5";
#endif

constexpr uint16_t kRawLimit = 180;
constexpr uint16_t kStepLimit = 12;
constexpr uint32_t kPowerWaitMs = 1500;
constexpr uint32_t kButtonWaitMs = 400;
