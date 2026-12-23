#pragma once

// Leave WIFI_SSID empty to start the "AlexaIR" setup access point.
#define WIFI_SSID ""
#define WIFI_PASS ""

// From https://portal.sinric.pro — credentials, then three devices.
// Leave the placeholders to run the learn page without connecting to Sinric.
#define APP_KEY "YOUR-APP-KEY"
#define APP_SECRET "YOUR-APP-SECRET"
#define TV_ID "YOUR-TV-ID"
#define STEREO_ID "YOUR-STEREO-ID"
#define ACTIVITY_ID "YOUR-ACTIVITY-ID"

// Instance id of the Activity mode, from the Sinric device template.
// The generated sketch calls it something like "Mode.1".
#define ACTIVITY_INSTANCE_ID ""

// Set true if the transmitter module lights when DAT is low.
#define IR_SEND_INVERTED false
