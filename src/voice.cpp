#include "voice.h"

#include "config.h"
#include "blaster.h"

#include <SinricPro.h>
#include <SinricProTV.h>
#include <SinricProSpeaker.h>
#include "SinricProDevice.h"
#include "Capabilities/ModeController.h"

namespace SINRICPRO_NAMESPACE {

class SinricProActivities : public SinricProDevice,
                            public ModeController<SinricProActivities> {
  friend class ModeController<SinricProActivities>;

 public:
  explicit SinricProActivities(const String& deviceId) : SinricProDevice(deviceId, "OTHER") {}
};

}  // namespace SINRICPRO_NAMESPACE

using SinricProActivities = SINRICPRO_NAMESPACE::SinricProActivities;

static bool configuredId(const char* value) {
  return value[0] != '\0' && strncmp(value, "YOUR-", 5) != 0;
}

static bool idsReady() {
  return configuredId(APP_KEY) && configuredId(APP_SECRET) && configuredId(TV_ID) &&
         configuredId(STEREO_ID) && configuredId(ACTIVITY_ID);
}

static bool onTvPower(const String& deviceId, bool& state) {
  (void)deviceId;
  blasterRequestPower("tv", state);
  return true;
}

static bool onTvMute(const String& deviceId, bool& mute) {
  (void)deviceId;
  (void)mute;
  blasterMute("tv");
  return true;
}

static bool onTvAdjustVolume(const String& deviceId, int& volumeDelta, bool volumeDefault) {
  (void)deviceId;
  (void)volumeDefault;
  blasterVolume("tv", volumeDelta);
  return true;
}

static bool onTvSetVolume(const String& deviceId, int& volume) {
  (void)deviceId;
  (void)volume;
  Serial.println("Ignoring absolute TV volume");
  return true;
}

static bool onStereoPower(const String& deviceId, bool& state) {
  (void)deviceId;
  blasterRequestPower("stereo", state);
  return true;
}

static bool onStereoMute(const String& deviceId, bool& mute) {
  (void)deviceId;
  (void)mute;
  blasterMute("stereo");
  return true;
}

static bool onStereoAdjustVolume(const String& deviceId, int& volumeDelta, bool volumeDefault) {
  (void)deviceId;
  (void)volumeDefault;
  blasterVolume("stereo", volumeDelta);
  return true;
}

static bool onStereoSetVolume(const String& deviceId, int& volume) {
  (void)deviceId;
  (void)volume;
  Serial.println("Ignoring absolute stereo volume");
  return true;
}

static bool onActivityMode(const String& deviceId, const String& instance, String& mode) {
  (void)deviceId;
  Serial.printf("Activity %s instance %s\n", mode.c_str(), instance.c_str());
  return blasterEnqueueScene(mode.c_str());
}

static bool onActivityModeSimple(const String& deviceId, String& mode) {
  (void)deviceId;
  Serial.printf("Activity %s\n", mode.c_str());
  return blasterEnqueueScene(mode.c_str());
}

bool voiceEnabled() { return idsReady(); }

bool voiceConnected() { return idsReady() && SinricPro.isConnected(); }

void voiceBegin() {
  if (!idsReady()) {
    Serial.println("Sinric ids are placeholders. Learn page only.");
    return;
  }

  SinricProTV& tv = SinricPro[TV_ID];
  tv.onPowerState(onTvPower);
  tv.onMute(onTvMute);
  tv.onAdjustVolume(onTvAdjustVolume);
  tv.onSetVolume(onTvSetVolume);

  SinricProSpeaker& stereo = SinricPro[STEREO_ID];
  stereo.onPowerState(onStereoPower);
  stereo.onMute(onStereoMute);
  stereo.onAdjustVolume(onStereoAdjustVolume);
  stereo.onSetVolume(onStereoSetVolume);

  SinricProActivities& activities = SinricPro[ACTIVITY_ID];
  if (ACTIVITY_INSTANCE_ID[0] != '\0') {
    activities.onSetMode(ACTIVITY_INSTANCE_ID, onActivityMode);
  }
  activities.onSetMode(onActivityModeSimple);

  SinricPro.onConnected([]() { Serial.println("Sinric connected"); });
  SinricPro.onDisconnected([]() { Serial.println("Sinric disconnected"); });
  SinricPro.begin(APP_KEY, APP_SECRET);
}

void voicePoll() {
  if (idsReady()) SinricPro.handle();
}
