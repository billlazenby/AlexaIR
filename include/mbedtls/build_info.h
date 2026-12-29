#pragma once

// Arduino-ESP32 2.x ships mbedtls/version.h, not mbedtls/build_info.h.
// SinricPro 5.1.1 includes the newer header on ESP32.
#include <mbedtls/version.h>
#ifndef MBEDTLS_VERSION_MAJOR
#define MBEDTLS_VERSION_MAJOR 2
#endif
