#pragma once

#include <Arduino.h>
#include "pins.h"

struct IrCode {
  char protocol[16];
  uint64_t value;
  uint16_t bits;
  uint16_t khz;
  uint16_t rawLen;
  uint16_t raw[kRawLimit];
  bool ok;
};

enum class StepOp : uint8_t { Send, Wait, OffIfOn };

struct SceneStep {
  StepOp op;
  char device[12];
  char slot[24];
  uint16_t waitMs;
};

struct Scene {
  char name[32];
  uint8_t count;
  SceneStep steps[kStepLimit];
  bool ok;
};

bool storeBegin();
bool storeSaveCode(const char* device, const char* slot, const IrCode& code);
bool storeLoadCode(const char* device, const char* slot, IrCode& code);
bool storePeekCode(const char* device, const char* slot, char* protocol, size_t protocolLen, uint64_t& value);
bool storeHasCode(const char* device, const char* slot);
String storeListCodes();

bool storeLoadScene(const char* name, Scene& scene);
String storeListScenes();
String storeSceneText(const char* name);
bool storeSaveScene(const Scene& scene);
bool storeSaveSceneText(const char* name, const String& text);

bool storePower(const char* device);
void storeSetPower(const char* device, bool on);
