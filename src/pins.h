#pragma once

#include <Arduino.h>

// Wemos D1 mini: D2 = GPIO4, D5 = GPIO14.
constexpr uint16_t kIrSendPin = 4;
constexpr uint16_t kIrRecvPin = 14;

constexpr uint16_t kRawLimit = 180;
constexpr uint16_t kStepLimit = 12;
constexpr uint32_t kPowerWaitMs = 1500;
constexpr uint32_t kButtonWaitMs = 400;
