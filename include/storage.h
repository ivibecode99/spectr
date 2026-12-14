#pragma once
#include <Arduino.h>
#include "device_intel.h"

// Persistent configuration via NVS (ESP32's flash-backed key/value store).
// Everything here survives reboot but is wiped by Factory Reset.
struct SpectrSettings {
    char apSsid[33] = "";          // empty => auto-generate SPECTR-XXXX
    char apPassword[64] = "spectr1234";
    char uplinkSsid[33] = "";      // optional: join an existing Wi-Fi network
    char uplinkPassword[64] = "";  // for internet-dependent utilities (DNS/ping/HTTP inspector)
    char webUiPassword[64] = "";   // empty => no auth required (first-run default)
    uint8_t apChannel = 6;
    bool apHidden = false;
    uint16_t wifiScanIntervalMs = 8000;
    uint16_t bleScanIntervalMs = 6000;
    bool monitoringEnabled = true;
    bool alertOnNewWifi = true;
    bool alertOnNewBle = true;
    bool alertOnDeauth = true;
    bool alertOnDeviceGone = false;
};

namespace storage {
void begin();
SpectrSettings& settings();
void save();                 // persist current settings() to NVS
void factoryReset();         // wipe NVS namespace + reboot

bool loadCustomSignatures(CustomSignature* out, size_t max);
bool saveCustomSignatures(const CustomSignature* in, size_t max);

String exportConfigJson();   // full config backup (settings + signatures)
bool importConfigJson(const String& json);
}
