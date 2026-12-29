#include "webui.h"

#if defined(ESP8266)
#include <ESP8266WebServer.h>
using IrWebServer = ESP8266WebServer;
#else
#include <WebServer.h>
using IrWebServer = WebServer;
#endif
#include <IRutils.h>
#include "blaster.h"
#include "store.h"

static IrWebServer server(80);
static bool capturing = false;
static char captureDevice[12] = "tv";
static char captureSlot[24] = "power_on";
static String lastResult = "Idle";

static const char kPageHead[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head><meta name=viewport content="width=device-width">
<title>AlexaIR</title>
<style>
body{font-family:sans-serif;margin:1rem;max-width:40rem}
label{display:block;margin:.4rem 0}
button,input,select{font:inherit}
pre{background:#f4f4f4;padding:.5rem}
</style></head><body>
<h1>AlexaIR</h1>
<p>Learn a button, then test it. Scenes run those saved codes.</p>
)HTML";


static const char* kSlots[] = {
    "power_on", "power_off", "power_toggle", "volume_up", "volume_down",
    "mute", "input_tv", "input_cd", "input_bluetooth"};
static const uint16_t kWaitChoices[] = {400, 800, 1500, 2000, 3000};
static const char* kProtocols[] = {
    "NEC", "SONY", "RC5", "RC6", "SAMSUNG", "LG", "PANASONIC", "JVC", "DENON"};
static void appendOption(String& body, const String& value, bool selected) {
  body += "<option";
  if (selected) body += " selected";
  body += ">";
  body += value;
  body += "</option>";
}

static void appendDeviceSlot(String& body) {
  body += "<label>Device <select name=device><option>tv</option><option>stereo</option></select></label>";
  body += "<label>Slot <select name=slot>";
  for (const char* slot : kSlots) appendOption(body, slot, false);
  body += "</select></label>";
}

static void appendDeviceSlotSelected(String& body, const String& device, const String& slot) {
  body += "<label>Device <select name=device>";
  appendOption(body, "tv", device == "tv");
  appendOption(body, "stereo", device == "stereo");
  body += "</select></label>";
  body += "<label>Slot <select name=slot>";
  for (const char* choice : kSlots) appendOption(body, choice, slot == choice);
  body += "</select></label>";
}

static void appendSceneOptions(String& body, const String& selected) {
  String names = storeListScenes();
  if (!names.length()) names = "Watch TV\nCD\nBluetooth";
  bool found = false;
  unsigned start = 0;
  while (start <= names.length()) {
    int end = names.indexOf('\n', start);
    if (end < 0) end = names.length();
    String name = names.substring(start, end);
    name.trim();
    start = static_cast<unsigned>(end) + 1;
    if (!name.length()) {
      if (static_cast<unsigned>(end) >= names.length()) break;
      continue;
    }
    appendOption(body, name, name == selected);
    if (name == selected) found = true;
    if (static_cast<unsigned>(end) >= names.length()) break;
  }
  if (!found && selected.length()) appendOption(body, selected, true);
}

static void beginPage() {
  server.client().print(F("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\n\r\n"));
}

static void writePage(String& body) {
  if (!body.length()) return;
  server.client().write(body.c_str(), body.length());
  body = String();
}

static void handleRoot() {
  beginPage();
  String body = FPSTR(kPageHead);
  body += "<h2>Learn</h2><form method=POST action=/learn>";
  appendDeviceSlot(body);
  body += "<button>Start learning</button></form>";
  body += "<p>";
  body += lastResult;
  body += "</p>";
  body += "<h2>Saved codes</h2><pre>";
  body += storeListCodes();
  body += "</pre>";
  String editDevice = server.hasArg("device") ? server.arg("device") : "tv";
  String editSlot = server.hasArg("slot") ? server.arg("slot") : "power_on";
  if (editDevice != "tv" && editDevice != "stereo") editDevice = "tv";
  bool slotOk = false;
  for (const char* choice : kSlots) {
    if (editSlot == choice) slotOk = true;
  }
  if (!slotOk) editSlot = "power_on";
  char savedProtocol[16] = "SAMSUNG";
  uint64_t savedValue = 0;
  bool hasCode = storePeekCode(editDevice.c_str(), editSlot.c_str(), savedProtocol, sizeof(savedProtocol), savedValue);
  body += "<h2>Edit code</h2>";
  body += "<form method=GET action=/>";
  appendDeviceSlotSelected(body, editDevice, editSlot);
  body += "<button>Load code</button></form>";
  body += "<form method=POST action=/code>";
  appendDeviceSlotSelected(body, editDevice, editSlot);
  body += "<label>Protocol <select name=protocol>";
  String protocol = savedProtocol;
  bool protocolListed = false;
  for (const char* choice : kProtocols) {
    if (protocol == choice) protocolListed = true;
    appendOption(body, choice, protocol == choice);
  }
  if (hasCode && !protocolListed) appendOption(body, protocol, true);
  body += "</select></label>";
  body += "<label>Hex value <input name=value value=\"";
  if (hasCode) body += uint64ToString(savedValue, 16);
  body += "\"></label>";
  body += "<p>Enter the 8-digit code only, such as E0E09966. Saving it replaces the learned timings.</p>";
  body += "<button>Save code</button></form>";
  body += "<h2>Test</h2><form method=POST action=/test>";
  appendDeviceSlot(body);
  body += "<button>Send</button></form>";
  writePage(body);
  String sceneName = server.hasArg("scene") ? server.arg("scene") : "Watch TV";
  Scene editing;
  bool hasScene = storeLoadScene(sceneName.c_str(), editing);
  if (hasScene) sceneName = editing.name;
  body += "<h2>Scenes</h2>";
  body += "<form method=GET action=/>";
  body += "<label>Scene <select name=scene>";
  appendSceneOptions(body, sceneName);
  body += "</select></label><button>Load</button></form>";
  body += "<form method=POST action=/scene>";
  body += "<label>Run <select name=name>";
  appendSceneOptions(body, sceneName);
  body += "</select></label><button>Run scene</button></form>";
  body += "<form method=POST action=/scene/save>";
  body += "<input type=hidden name=name value=\"";
  body += sceneName;
  body += "\">";
  body += "<p>Editing ";
  body += sceneName;
  body += ". Unused steps are skipped.</p>";
  const char* devices[] = {"tv", "stereo"};
  const char* ops[] = {"send", "wait", "off_if_on"};
  for (uint8_t i = 0; i < kStepLimit; ++i) {
    const bool filled = hasScene && i < editing.count;
    const SceneStep blank = {};
    const SceneStep& step = filled ? editing.steps[i] : blank;
    String op = filled ? (step.op == StepOp::Wait ? "wait" : step.op == StepOp::OffIfOn ? "off_if_on" : "send") : "";
    body += "<p>Step ";
    body += i + 1;
    body += " <select name=op";
    body += i;
    body += "><option value=\"\">skip</option>";
    for (const char* choice : ops) {
      body += "<option";
      if (op == choice) body += " selected";
      body += ">";
      body += choice;
      body += "</option>";
    }
    body += "</select> ";
    body += "<select name=device";
    body += i;
    body += ">";
    for (const char* device : devices) appendOption(body, device, strcmp(step.device, device) == 0);
    body += "</select> ";
    body += "<select name=slot";
    body += i;
    body += ">";
    for (const char* slot : kSlots) appendOption(body, slot, strcmp(step.slot, slot) == 0);
    body += "</select> ";
    body += "<select name=ms";
    body += i;
    body += ">";
    bool waitListed = !filled || step.op != StepOp::Wait;
    for (uint16_t waitMs : kWaitChoices) {
      if (filled && step.waitMs == waitMs) waitListed = true;
      appendOption(body, String(waitMs), filled && step.waitMs == waitMs);
    }
    if (!waitListed) appendOption(body, String(step.waitMs), true);
    body += "</select></p>";
    writePage(body);
  }
  body += "<button>Save scene</button></form>";
  body += "<h2>Remembered power</h2>";
  body += "<p>TV ";
  body += storePower("tv") ? "on" : "off";
  body += ", stereo ";
  body += storePower("stereo") ? "on" : "off";
  body += "</p><form method=POST action=/power>";
  body += "<label>Device <select name=device><option>tv</option><option>stereo</option></select></label>";
  body += "<label>State <select name=on><option value=1>on</option><option value=0>off</option></select></label>";
  body += "<button>Set</button></form></body></html>";
  writePage(body);
  server.client().stop();
}

static void handleLearn() {
  strlcpy(captureDevice, server.arg("device").c_str(), sizeof(captureDevice));
  strlcpy(captureSlot, server.arg("slot").c_str(), sizeof(captureSlot));
  capturing = true;
  blasterStartLearn();
  lastResult = String("Point the remote at the receiver and press ") + captureDevice + " " + captureSlot + ".";
  server.sendHeader("Location", "/");
  server.send(303);
}

static void handleTest() {
  blasterEnqueueSend(server.arg("device").c_str(), server.arg("slot").c_str());
  lastResult = "Queued send.";
  server.sendHeader("Location", "/");
  server.send(303);
}

static void handleScene() {
  bool ok = blasterEnqueueScene(server.arg("name").c_str());
  lastResult = ok ? "Queued scene." : "Scene not found.";
  server.sendHeader("Location", "/");
  server.send(303);
}

static void handleSaveScene() {
  Scene scene;
  memset(&scene, 0, sizeof(scene));
  strlcpy(scene.name, server.arg("name").c_str(), sizeof(scene.name));
  for (uint8_t i = 0; i < kStepLimit; ++i) {
    String op = server.arg(String("op") + i);
    if (op == "" || op == "skip") continue;
    SceneStep& step = scene.steps[scene.count];
    memset(&step, 0, sizeof(step));
    if (op == "wait") {
      step.op = StepOp::Wait;
      step.waitMs = server.arg(String("ms") + i).toInt();
      if (!step.waitMs) continue;
    } else if (op == "off_if_on") {
      step.op = StepOp::OffIfOn;
      strlcpy(step.device, server.arg(String("device") + i).c_str(), sizeof(step.device));
    } else if (op == "send") {
      step.op = StepOp::Send;
      strlcpy(step.device, server.arg(String("device") + i).c_str(), sizeof(step.device));
      strlcpy(step.slot, server.arg(String("slot") + i).c_str(), sizeof(step.slot));
    } else {
      continue;
    }
    scene.count++;
  }
  bool ok = scene.count && storeSaveScene(scene);
  lastResult = ok ? "Scene saved." : "Scene needs at least one step.";
  String loc = "/?scene=";
  String name = scene.name;
  name.replace(" ", "%20");
  loc += name;
  server.sendHeader("Location", loc);
  server.send(303);
}

static bool knownSlot(const String& slot) {
  for (const char* choice : kSlots) {
    if (slot == choice) return true;
  }
  return false;
}

static void handleSaveCode() {
  String device = server.arg("device");
  String slot = server.arg("slot");
  if ((device != "tv" && device != "stereo") || !knownSlot(slot)) {
    lastResult = "Unknown device or slot.";
    server.sendHeader("Location", "/");
    server.send(303);
    return;
  }

  IrCode code;
  memset(&code, 0, sizeof(code));
  String protocol = server.arg("protocol");
  if (strToDecodeType(protocol.c_str()) == decode_type_t::UNKNOWN) protocol = "SAMSUNG";
  strlcpy(code.protocol, protocol.c_str(), sizeof(code.protocol));
  code.bits = 32;
  code.khz = 38;
  String hex = server.arg("value");
  hex.trim();
  if (hex.startsWith("0x") || hex.startsWith("0X")) hex = hex.substring(2);
  code.value = strtoull(hex.c_str(), nullptr, 16);
  bool ok = code.value != 0 && storeSaveCode(device.c_str(), slot.c_str(), code);
  lastResult = ok ? String("Saved ") + device + " " + slot + " as " + protocol + " " + hex + "."
                  : "Enter an 8-digit hex code.";
  server.sendHeader("Location", "/?device=" + device + "&slot=" + slot);
  server.send(303);
}

static void handlePower() {
  storeSetPower(server.arg("device").c_str(), server.arg("on") == "1");
  lastResult = "Power memory updated.";
  server.sendHeader("Location", "/");
  server.send(303);
}

void webuiBegin() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/learn", HTTP_POST, handleLearn);
  server.on("/test", HTTP_POST, handleTest);
  server.on("/scene", HTTP_POST, handleScene);
  server.on("/scene/save", HTTP_POST, handleSaveScene);
  server.on("/code", HTTP_POST, handleSaveCode);
  server.on("/power", HTTP_POST, handlePower);
  server.begin();
  Serial.printf("Learn page at http://%s/\n", WiFi.localIP().toString().c_str());
}

void webuiPoll() {
  server.handleClient();
  if (!capturing) return;
  IrCode captured;
  if (blasterTakeLearn(captureDevice, captureSlot, captured)) {
    capturing = false;
      lastResult = String("Saved ") + captureDevice + " " + captureSlot + " as " + captured.protocol +
                   " (" + captured.rawLen + " timings). Test it before learning the next button.";
    }
}
