#include "store.h"

#include <ArduinoJson.h>
#include <IRutils.h>
#include <LittleFS.h>

static bool ensureFs() {
#if defined(ESP8266)
  if (LittleFS.begin()) return true;
  LittleFS.format();
  return LittleFS.begin();
#else
  if (LittleFS.begin(false)) return true;
  return LittleFS.begin(true);
#endif
}

static String codePath(const char* device, const char* slot) {
  String path = "/c/";
  path += device;
  path += "_";
  path += slot;
  path += ".json";
  return path;
}

static String scenePath(const char* name) {
  String path = "/s/";
  for (const char* p = name; *p; ++p) {
    char c = *p;
    if (c == ' ') c = '_';
    else if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    path += c;
  }
  path += ".json";
  return path;
}

static void setStep(SceneStep& step, StepOp op, const char* device, const char* slot, uint16_t waitMs) {
  memset(&step, 0, sizeof(step));
  step.op = op;
  if (device) strlcpy(step.device, device, sizeof(step.device));
  if (slot) strlcpy(step.slot, slot, sizeof(step.slot));
  step.waitMs = waitMs;
}

static void seedScenes() {
  if (LittleFS.exists("/s/watch_tv.json")) return;

  Scene watch;
  memset(&watch, 0, sizeof(watch));
  strncpy(watch.name, "Watch TV", sizeof(watch.name) - 1);
  watch.count = 5;
  setStep(watch.steps[0], StepOp::Send, "tv", "power_on", 0);
  setStep(watch.steps[1], StepOp::Wait, "", "", kPowerWaitMs);
  setStep(watch.steps[2], StepOp::Send, "stereo", "power_on", 0);
  setStep(watch.steps[3], StepOp::Wait, "", "", kPowerWaitMs);
  setStep(watch.steps[4], StepOp::Send, "stereo", "input_tv", 0);
  storeSaveScene(watch);

  Scene cd;
  memset(&cd, 0, sizeof(cd));
  strncpy(cd.name, "CD", sizeof(cd.name) - 1);
  cd.count = 5;
  setStep(cd.steps[0], StepOp::Send, "stereo", "power_on", 0);
  setStep(cd.steps[1], StepOp::Wait, "", "", kPowerWaitMs);
  setStep(cd.steps[2], StepOp::Send, "stereo", "input_cd", 0);
  setStep(cd.steps[3], StepOp::Wait, "", "", kButtonWaitMs);
  setStep(cd.steps[4], StepOp::OffIfOn, "tv", "", 0);
  storeSaveScene(cd);

  Scene bt;
  memset(&bt, 0, sizeof(bt));
  strncpy(bt.name, "Bluetooth", sizeof(bt.name) - 1);
  bt.count = 5;
  setStep(bt.steps[0], StepOp::Send, "stereo", "power_on", 0);
  setStep(bt.steps[1], StepOp::Wait, "", "", kPowerWaitMs);
  setStep(bt.steps[2], StepOp::Send, "stereo", "input_bluetooth", 0);
  setStep(bt.steps[3], StepOp::Wait, "", "", kButtonWaitMs);
  setStep(bt.steps[4], StepOp::OffIfOn, "tv", "", 0);
  storeSaveScene(bt);
}

bool storeBegin() {
  if (!ensureFs()) return false;
  LittleFS.mkdir("/c");
  LittleFS.mkdir("/s");
  seedScenes();
  return true;
}

bool storeSaveCode(const char* device, const char* slot, const IrCode& code) {
  JsonDocument doc;
  doc["protocol"] = code.protocol;
  doc["bits"] = code.bits;
  doc["khz"] = code.khz;
  doc["value"] = uint64ToString(code.value, 16);
  JsonArray raw = doc["raw"].to<JsonArray>();
  uint16_t n = code.rawLen;
  if (n > kRawLimit) n = kRawLimit;
  for (uint16_t i = 0; i < n; ++i) raw.add(code.raw[i]);

  File file = LittleFS.open(codePath(device, slot), "w");
  if (!file) return false;
  bool ok = serializeJson(doc, file) > 0;
  file.close();
  return ok;
}

bool storeLoadCode(const char* device, const char* slot, IrCode& code) {
  memset(&code, 0, sizeof(code));
  File file = LittleFS.open(codePath(device, slot), "r");
  if (!file) return false;
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, file);
  file.close();
  if (err) return false;

  strlcpy(code.protocol, doc["protocol"] | "RAW", sizeof(code.protocol));
  code.bits = doc["bits"] | 0;
  code.khz = doc["khz"] | 38;
  const char* hex = doc["value"] | "0";
  code.value = strtoull(hex, nullptr, 16);
  JsonArray raw = doc["raw"].as<JsonArray>();
  code.rawLen = 0;
  for (uint16_t value : raw) {
    if (code.rawLen >= kRawLimit) break;
    code.raw[code.rawLen++] = value;
  }
  code.ok = code.rawLen > 0 || code.bits > 0;
  return code.ok;
}

static String quotedAfter(const String& text, const char* key) {
  String needle = "\"";
  needle += key;
  needle += "\"";
  int at = text.indexOf(needle);
  if (at < 0) return "";
  at = text.indexOf('"', at + needle.length());
  if (at < 0) return "";
  int end = text.indexOf('"', at + 1);
  if (end < 0) return "";
  return text.substring(at + 1, end);
}

bool storePeekCode(const char* device, const char* slot, char* protocol, size_t protocolLen, uint64_t& value) {
  if (protocol && protocolLen) protocol[0] = '\0';
  value = 0;
  File file = LittleFS.open(codePath(device, slot), "r");
  if (!file) return false;
  String head;
  while (file.available() && head.length() < 160) head += static_cast<char>(file.read());
  file.close();
  String savedProtocol = quotedAfter(head, "protocol");
  String hex = quotedAfter(head, "value");
  if (protocol && protocolLen && savedProtocol.length()) {
    strlcpy(protocol, savedProtocol.c_str(), protocolLen);
  }
  if (hex.startsWith("0x") || hex.startsWith("0X")) hex = hex.substring(2);
  value = strtoull(hex.c_str(), nullptr, 16);
  return value != 0;
}

bool storeHasCode(const char* device, const char* slot) {
  return LittleFS.exists(codePath(device, slot));
}

static String fileLeaf(String name) {
  int slash = name.lastIndexOf('/');
  if (slash >= 0) name = name.substring(slash + 1);
  name.replace(".json", "");
  return name;
}

String storeListCodes() {
  String out;
#if defined(ESP8266)
  Dir dir = LittleFS.openDir("/c");
  while (dir.next()) {
    if (out.length()) out += "\n";
    out += fileLeaf(dir.fileName());
  }
#else
  File dir = LittleFS.open("/c");
  if (!dir) return out;
  for (File file = dir.openNextFile(); file; file = dir.openNextFile()) {
    if (out.length()) out += "\n";
    out += fileLeaf(file.name());
    file.close();
  }
#endif
  return out;
}

static const char* opName(StepOp op) {
  switch (op) {
    case StepOp::Send: return "send";
    case StepOp::Wait: return "wait";
    case StepOp::OffIfOn: return "off_if_on";
  }
  return "wait";
}

static StepOp opFromName(const char* name) {
  if (strcmp(name, "send") == 0) return StepOp::Send;
  if (strcmp(name, "off_if_on") == 0) return StepOp::OffIfOn;
  return StepOp::Wait;
}

bool storeSaveScene(const Scene& scene) {
  JsonDocument doc;
  doc["name"] = scene.name;
  JsonArray steps = doc["steps"].to<JsonArray>();
  for (uint8_t i = 0; i < scene.count && i < kStepLimit; ++i) {
    JsonObject step = steps.add<JsonObject>();
    step["op"] = opName(scene.steps[i].op);
    step["device"] = scene.steps[i].device;
    step["slot"] = scene.steps[i].slot;
    step["ms"] = scene.steps[i].waitMs;
  }
  File file = LittleFS.open(scenePath(scene.name), "w");
  if (!file) return false;
  bool ok = serializeJson(doc, file) > 0;
  file.close();
  return ok;
}

bool storeLoadScene(const char* name, Scene& scene) {
  memset(&scene, 0, sizeof(scene));
  File file = LittleFS.open(scenePath(name), "r");
  if (!file) {
    String wanted = name;
    wanted.toLowerCase();
#if defined(ESP8266)
    Dir dir = LittleFS.openDir("/s");
    while (dir.next()) {
      File candidate = dir.openFile("r");
#else
    File dir = LittleFS.open("/s");
    for (File candidate = dir.openNextFile(); candidate; candidate = dir.openNextFile()) {
#endif
      JsonDocument doc;
      if (deserializeJson(doc, candidate)) {
        candidate.close();
        continue;
      }
      candidate.close();
      String stored = doc["name"] | "";
      stored.toLowerCase();
      if (stored == wanted) {
        file = LittleFS.open(scenePath(doc["name"] | name), "r");
        break;
      }
    }
  }
  if (!file) return false;
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, file);
  file.close();
  if (err) return false;
  strlcpy(scene.name, doc["name"] | name, sizeof(scene.name));
  scene.count = 0;
  for (JsonObject step : doc["steps"].as<JsonArray>()) {
    if (scene.count >= kStepLimit) break;
    SceneStep& dst = scene.steps[scene.count++];
    dst.op = opFromName(step["op"] | "wait");
    strlcpy(dst.device, step["device"] | "", sizeof(dst.device));
    strlcpy(dst.slot, step["slot"] | "", sizeof(dst.slot));
    dst.waitMs = step["ms"] | 0;
  }
  scene.ok = scene.count > 0;
  return scene.ok;
}

String storeListScenes() {
  String out;
#if defined(ESP8266)
  Dir dir = LittleFS.openDir("/s");
  while (dir.next()) {
    File file = dir.openFile("r");
    String fallback = dir.fileName();
#else
  File dir = LittleFS.open("/s");
  if (!dir) return out;
  for (File file = dir.openNextFile(); file; file = dir.openNextFile()) {
    String fallback = file.name();
#endif
    JsonDocument doc;
    if (!deserializeJson(doc, file)) {
      if (out.length()) out += "\n";
      out += doc["name"] | fileLeaf(fallback);
    }
    file.close();
  }
  return out;
}

bool storeSaveSceneText(const char* name, const String& text) {
  Scene scene;
  memset(&scene, 0, sizeof(scene));
  strlcpy(scene.name, name, sizeof(scene.name));
  unsigned start = 0;
  while (start < text.length() && scene.count < kStepLimit) {
    int end = text.indexOf('\n', static_cast<unsigned int>(start));
    if (end < 0) end = text.length();
    String line = text.substring(start, end);
    line.trim();
    start = end + 1;
    if (!line.length() || line[0] == '#') continue;

    SceneStep& step = scene.steps[scene.count];
    memset(&step, 0, sizeof(step));
    if (line.startsWith("wait ")) {
      step.op = StepOp::Wait;
      step.waitMs = line.substring(5).toInt();
    } else if (line.startsWith("off_if_on ")) {
      step.op = StepOp::OffIfOn;
      strlcpy(step.device, line.substring(11).c_str(), sizeof(step.device));
    } else if (line.startsWith("send ")) {
      step.op = StepOp::Send;
      int split = line.indexOf(' ', 5);
      if (split < 0) continue;
      String device = line.substring(5, split);
      String slot = line.substring(split + 1);
      slot.trim();
      strlcpy(step.device, device.c_str(), sizeof(step.device));
      strlcpy(step.slot, slot.c_str(), sizeof(step.slot));
    } else {
      continue;
    }
    scene.count++;
  }
  if (!scene.count) return false;
  return storeSaveScene(scene);
}

String storeSceneText(const char* name) {
  Scene scene;
  if (!storeLoadScene(name, scene)) return "";
  String text;
  for (uint8_t i = 0; i < scene.count; ++i) {
    if (text.length()) text += "\n";
    const SceneStep& step = scene.steps[i];
    if (step.op == StepOp::Wait) {
      text += "wait ";
      text += step.waitMs;
    } else if (step.op == StepOp::OffIfOn) {
      text += "off_if_on ";
      text += step.device;
    } else {
      text += "send ";
      text += step.device;
      text += " ";
      text += step.slot;
    }
  }
  return text;
}

bool storePower(const char* device) {
  File file = LittleFS.open("/state.json", "r");
  if (!file) return false;
  JsonDocument doc;
  if (deserializeJson(doc, file)) {
    file.close();
    return false;
  }
  file.close();
  return doc[device] | false;
}

void storeSetPower(const char* device, bool on) {
  JsonDocument doc;
  File file = LittleFS.open("/state.json", "r");
  if (file) {
    deserializeJson(doc, file);
    file.close();
  }
  doc[device] = on;
  file = LittleFS.open("/state.json", "w");
  if (!file) return;
  serializeJson(doc, file);
  file.close();
}
