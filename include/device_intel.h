#pragma once
#include <Arduino.h>
#include "device_record.h"

// Custom, user-defined matching rule ("if BLE name contains X" / "if MAC
// prefix is Y") so people can tag their own hardware (e.g. a work badge,
// a lab ESP32) without a firmware rebuild.
struct CustomSignature {
    bool used = false;
    char label[24] = {0};
    char matchSubstr[24] = {0};   // matched against name (BLE) or SSID (Wi-Fi), case-insensitive, empty = skip
    uint8_t matchOui[3] = {0};    // matched against first 3 MAC bytes, all-zero = skip
    bool hasOui = false;
    RadioType radio = RadioType::RADIO_BLE;
};

// ---- Device Intelligence engine ----
// Everything here is explicitly heuristic. See docs/DETECTION_METHODOLOGY.md
// for what each signature is actually based on and its known false-positive
// modes. SPECTR never reports a classification as "confirmed" — only as a
// best-effort class + a confidence tier the UI must always display next to it.
namespace device_intel {

void begin(); // loads custom signatures from NVS

// Classifies / re-classifies an AP record in place based on SSID, OUI, and
// behavior observed so far (open+hidden+Espressif OUI => likely ESP32 tool,
// SSID keyword matches for known pentest platforms, etc).
void classifyWifiAp(WifiApRecord& ap);

// Classifies / re-classifies a BLE record in place based on manufacturer
// company ID + payload shape, advertised name, and service UUIDs.
void classifyBle(BleDeviceRecord& dev);

const char* classToString(DeviceClass c);
const char* confidenceToString(Confidence c);

// Custom signature management (persisted to NVS by storage.cpp)
bool addCustomSignature(const CustomSignature& sig);
bool removeCustomSignature(size_t index);
size_t listCustomSignatures(CustomSignature* out, size_t max);
String customSignaturesToJson();

} // namespace device_intel
