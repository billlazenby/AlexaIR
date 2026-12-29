#include "blaster.h"

#include <ArduinoJson.h>
#include <IRrecv.h>
#include <IRsend.h>
#include <IRutils.h>
#include <LittleFS.h>
#include "config.h"
#include "display.h"

static bool outputInverted = IR_SEND_INVERTED;
static bool outputCarrier = true;
alignas(IRsend) static uint8_t irsendStorage[sizeof(IRsend)];
static IRsend* irsend = nullptr;
static IRrecv irrecv(kIrRecvPin, 240, 50, true);

static void makeSender() {
  irsend = new (irsendStorage) IRsend(kIrSendPin, outputInverted, outputCarrier);
  irsend->begin();
}

static void loadOutputSettings() {
  File file = LittleFS.open("/ir.json", "r");
  if (!file) return;
  JsonDocument doc;
  if (!deserializeJson(doc, file)) {
    outputInverted = doc["invert"] | outputInverted;
    outputCarrier = doc["carrier"] | outputCarrier;
  }
  file.close();
}

static void saveOutputSettings() {
  JsonDocument doc;
  doc["invert"] = outputInverted;
  doc["carrier"] = outputCarrier;
  File file = LittleFS.open("/ir.json", "w");
  if (!file) return;
  serializeJson(doc, file);
  file.close();
}

static SceneStep queueSteps[kStepLimit * 2];
static uint8_t queueHead = 0;
static uint8_t queueCount = 0;
static uint32_t waitUntil = 0;
static bool learning = false;

static bool enqueue(const SceneStep& step) {
  if (queueCount >= sizeof(queueSteps) / sizeof(queueSteps[0])) return false;
  uint8_t index = (queueHead + queueCount) % (sizeof(queueSteps) / sizeof(queueSteps[0]));
  queueSteps[index] = step;
  queueCount++;
  return true;
}

bool blasterBegin() {
  loadOutputSettings();
  makeSender();
  irsend->calibrate(38000);
  irrecv.enableIRIn();
  return true;
}

static uint16_t carrierBurst(bool onIsHigh, uint32_t ms) {
  uint16_t lows = 0;
  uint32_t started = millis();
  uint32_t fed = started;
  pinMode(kIrSendPin, OUTPUT);
  while (millis() - started < ms) {
    digitalWrite(kIrSendPin, onIsHigh ? HIGH : LOW);
    delayMicroseconds(13);
    digitalWrite(kIrSendPin, onIsHigh ? LOW : HIGH);
    delayMicroseconds(13);
    if (digitalRead(kIrRecvPin) == LOW) lows++;
    if (millis() - fed >= 20) {
#if defined(ESP8266)
      ESP.wdtFeed();
#else
      yield();
#endif
      fed = millis();
    }
  }
  digitalWrite(kIrSendPin, LOW);
  return lows;
}

String blasterGlowLoopback() {
  irrecv.disableIRIn();
  pinMode(kIrRecvPin, INPUT_PULLUP);
  delay(30);
  int idle = digitalRead(kIrRecvPin);
  uint16_t normal = carrierBurst(true, 250);
  delay(40);
  uint16_t inverted = carrierBurst(false, 250);
  bool sawNormal = normal > 80;
  bool sawInverted = inverted > 80;
  if (sawNormal && sawInverted) {
    // Both tests are 38 kHz, only shifted by half a cycle. This module lights on HIGH.
    outputInverted = false;
    saveOutputSettings();
  } else if (sawInverted && !sawNormal) {
    outputInverted = true;
    saveOutputSettings();
  } else if (sawNormal) {
    outputInverted = false;
    saveOutputSettings();
  }
  makeSender();
  irrecv.enableIRIn();
  Serial.printf("Loopback idle=%d normal=%u inverted=%u\n", idle, normal, inverted);
  if (idle == LOW && !sawNormal && !sawInverted) {
    return String("Receiver pin is stuck low. Check receiver OUT on ") + kIrRecvLabel +
           ", VCC on 3.3V, and a shared ground.";
  }
  if (sawNormal || sawInverted) {
    return "Receiver saw the infrared beam. Polarity is normal. Hold the clear LED an inch from the device, re-learn power, and test.";
  }
  return "Receiver did not see a beam. Point the clear LED at the receiver, about an inch away, and try again. On this module, 5V on VCC does not power the infrared LED.";
}

void blasterToggleInvert() {
  outputInverted = !outputInverted;
  saveOutputSettings();
  makeSender();
}

void blasterToggleCarrier() {
  outputCarrier = !outputCarrier;
  saveOutputSettings();
  makeSender();
}

String blasterOutputStatus() {
  String status = outputInverted ? "LED polarity inverted" : "LED polarity normal";
  status += outputCarrier ? ", 38 kHz carrier on" : ", carrier off (envelope only)";
  return status;
}

void blasterEnqueueSend(const char* device, const char* slot) {
  SceneStep step = {};
  step.op = StepOp::Send;
  strlcpy(step.device, device, sizeof(step.device));
  strlcpy(step.slot, slot, sizeof(step.slot));
  enqueue(step);
}

void blasterEnqueueWait(uint16_t ms) {
  SceneStep step = {};
  step.op = StepOp::Wait;
  step.waitMs = ms;
  enqueue(step);
}

void blasterEnqueueOffIfOn(const char* device) {
  SceneStep step = {};
  step.op = StepOp::OffIfOn;
  strlcpy(step.device, device, sizeof(step.device));
  enqueue(step);
}

bool blasterEnqueueScene(const char* name) {
  Scene scene;
  if (!storeLoadScene(name, scene)) {
    Serial.printf("No scene named %s\n", name);
    return false;
  }
  for (uint8_t i = 0; i < scene.count; ++i) enqueue(scene.steps[i]);
  return true;
}

void blasterRequestPower(const char* device, bool on) {
  const char* discrete = on ? "power_on" : "power_off";
  if (storeHasCode(device, discrete)) {
    if (storePower(device) == on) return;
    blasterEnqueueSend(device, discrete);
    storeSetPower(device, on);
    return;
  }
  if (!storeHasCode(device, "power_toggle")) {
    Serial.printf("Missing %s %s\n", device, discrete);
    return;
  }
  if (storePower(device) == on) return;
  blasterEnqueueSend(device, "power_toggle");
  storeSetPower(device, on);
}

void blasterVolume(const char* device, int delta) {
  if (delta == 0) return;
  const char* slot = delta > 0 ? "volume_up" : "volume_down";
  int pulses = abs(delta) / 10;
  if (pulses < 1) pulses = 1;
  if (pulses > 5) pulses = 5;
  for (int i = 0; i < pulses; ++i) {
    blasterEnqueueSend(device, slot);
    blasterEnqueueWait(kButtonWaitMs);
  }
}

void blasterMute(const char* device) {
  if (storeHasCode(device, "mute")) blasterEnqueueSend(device, "mute");
  else Serial.printf("Missing %s mute\n", device);
}

bool blasterStartLearn() {
  learning = true;
  queueCount = 0;
  irrecv.enableIRIn();
  return true;
}

void blasterStopLearn() {
  learning = false;
}

static void printCode(const char* action, const char* device, const char* slot, const IrCode& code) {
  Serial.printf("%s %s %s protocol=%s bits=%u khz=%u value=0x%s raw=%u:",
                action, device, slot, code.protocol, code.bits, code.khz ? code.khz : 38,
                uint64ToString(code.value, 16).c_str(), code.rawLen);
  for (uint16_t i = 0; i < code.rawLen; ++i) {
    Serial.print(' ');
    Serial.print(code.raw[i]);
  }
  Serial.println();
  char note[22];
  snprintf(note, sizeof(note), "%s %s", device, slot);
  displayNote(note);
}

bool blasterTakeLearn(const char* device, const char* slot, IrCode& captured) {
  decode_results results;
  if (!irrecv.decode(&results)) return false;
  if (results.repeat || getCorrectedRawLength(&results) < 6) {
    irrecv.resume();
    return false;
  }
  memset(&captured, 0, sizeof(captured));
  if (results.decode_type == UNKNOWN || results.decode_type == UNUSED) {
    strlcpy(captured.protocol, "RAW", sizeof(captured.protocol));
  } else {
    strlcpy(captured.protocol, typeToString(results.decode_type).c_str(), sizeof(captured.protocol));
    captured.value = results.value;
    captured.bits = results.bits;
  }
  captured.khz = 38;
    captured.rawLen = 0;
    if (results.rawlen > 1) {
      for (uint16_t i = 1; i < results.rawlen && captured.rawLen < kRawLimit; ++i) {
        uint32_t usecs = results.rawbuf[i] * kRawTick;
        while (usecs > UINT16_MAX && captured.rawLen + 1 < kRawLimit) {
          captured.raw[captured.rawLen++] = UINT16_MAX;
          captured.raw[captured.rawLen++] = 0;
          usecs -= UINT16_MAX;
        }
        if (captured.rawLen >= kRawLimit) break;
        captured.raw[captured.rawLen++] = static_cast<uint16_t>(usecs);
      }
    }
    irrecv.resume();
    if (captured.rawLen < 6) {
      Serial.printf("Ignored %s capture, raw length %u\n", device, captured.rawLen);
      return false;
    }
  captured.ok = true;
  if (!storeSaveCode(device, slot, captured)) {
    captured.ok = false;
    Serial.println("Failed to save learned code");
    return false;
  }
  learning = false;
  printCode("Learned", device, slot, captured);
  return true;
}

bool blasterBusy() {
  return learning || queueCount > 0 || millis() < waitUntil;
}

static void sendLocked(const IrCode& code) {
#if defined(ESP8266)
  noInterrupts();
#endif
  if (code.rawLen >= 6) {
    irsend->sendRaw(code.raw, code.rawLen, code.khz ? code.khz : 38);
  } else if (code.bits > 0) {
    irsend->send(strToDecodeType(code.protocol), code.value, code.bits, 0);
  }
#if defined(ESP8266)
  interrupts();
  ESP.wdtFeed();
#else
  yield();
#endif
}

static void transmit(const IrCode& code) {
  irrecv.disableIRIn();
  delay(2);
  sendLocked(code);
  delay(45);
  sendLocked(code);
  irrecv.enableIRIn();
}

static void notePowerSlot(const char* device, const char* slot) {
  if (strcmp(slot, "power_on") == 0) storeSetPower(device, true);
  else if (strcmp(slot, "power_off") == 0) storeSetPower(device, false);
  else if (strcmp(slot, "power_toggle") == 0) storeSetPower(device, !storePower(device));
}

void blasterPoll() {
  if (learning) return;
  if (millis() < waitUntil) return;
  if (queueCount == 0) return;

  SceneStep step = queueSteps[queueHead];
  queueHead = (queueHead + 1) % (sizeof(queueSteps) / sizeof(queueSteps[0]));
  queueCount--;

  if (step.op == StepOp::Wait) {
    waitUntil = millis() + step.waitMs;
    return;
  }
  if (step.op == StepOp::OffIfOn) {
    if (storePower(step.device)) blasterRequestPower(step.device, false);
    return;
  }

  IrCode code;
  if (!storeLoadCode(step.device, step.slot, code)) {
    Serial.printf("No code for %s %s\n", step.device, step.slot);
    return;
  }
  printCode("Send", step.device, step.slot, code);
  transmit(code);
  notePowerSlot(step.device, step.slot);
  waitUntil = millis() + 50;
}
