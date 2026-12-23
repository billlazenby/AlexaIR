#pragma once

#include "store.h"

bool blasterBegin();
void blasterPoll();
bool blasterBusy();

void blasterEnqueueSend(const char* device, const char* slot);
void blasterEnqueueWait(uint16_t ms);
void blasterEnqueueOffIfOn(const char* device);
bool blasterEnqueueScene(const char* name);
void blasterRequestPower(const char* device, bool on);
void blasterVolume(const char* device, int delta);
void blasterMute(const char* device);

bool blasterStartLearn();
bool blasterTakeLearn(const char* device, const char* slot, IrCode& captured);
void blasterStopLearn();
void blasterToggleInvert();
void blasterToggleCarrier();
String blasterGlowLoopback();
String blasterOutputStatus();
