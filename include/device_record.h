#pragma once
#include <Arduino.h>
#include "spectr_config.h"

// ---- Shared record types used across wifi_scanner / ble_scanner / device_intel ----

// Prefixed (RADIO_*) because Arduino's WiFi.h #defines WIFI_AP as a macro
// for WIFI_MODE_AP, which would otherwise mangle this enum value wherever
// WiFi.h is included (see the Confidence enum's C_ prefix, same reason).
enum class RadioType : uint8_t { RADIO_WIFI, RADIO_BLE };

enum class DeviceClass : uint8_t {
    UNKNOWN = 0,
    WIFI_ROUTER,
    WIFI_HIDDEN,
    FLIPPER_ZERO,
    ESP32_DEVICE,
    PWNAGOTCHI,
    WIFI_PINEAPPLE,
    APPLE_AIRTAG,
    TILE_TRACKER,
    SAMSUNG_SMARTTAG,
    IOT_DEVICE,
    SMART_HOME,
    CAMERA,
    SMART_GLASSES,
    PHONE_OR_LAPTOP,
    AUDIO_ACCESSORY,
    WEARABLE,
    CUSTOM_SIGNATURE
};

// Confidence is always heuristic — SPECTR never claims certainty about
// device identity. See docs/DETECTION_METHODOLOGY.md.
// Prefixed (not plain LOW/HIGH/MEDIUM) because Arduino.h's esp32-hal-gpio.h
// #defines LOW and HIGH as digitalWrite() pin-state macros, which would
// otherwise silently mangle this enum wherever Arduino.h is included first.
enum class Confidence : uint8_t { C_NONE = 0, C_LOW, C_MEDIUM, C_HIGH };

struct RssiSample {
    int8_t rssi;
    uint32_t t; // millis() at capture
};

struct WifiApRecord {
    bool used = false;
    uint8_t bssid[6] = {0};
    char ssid[33] = {0};        // up to 32 chars + NUL; empty => hidden
    bool hidden = false;
    uint8_t channel = 0;
    int8_t rssi = -127;
    uint8_t encType = 0;        // mirrors wifi_auth_mode_t
    uint32_t firstSeen = 0;
    uint32_t lastSeen = 0;
    uint16_t beaconCount = 0;
    uint16_t probeRespCount = 0;
    uint16_t deauthCount = 0;
    uint32_t deauthWindowStart = 0;
    uint16_t deauthInWindow = 0;
    bool deauthAlert = false;
    bool evilTwinSuspect = false;
    bool duplicateSuspect = false;
    DeviceClass devClass = DeviceClass::WIFI_ROUTER;
    Confidence classConfidence = Confidence::C_NONE;
    bool favorite = false;
    bool ignored = false;
    char note[MAX_NOTE_LEN] = {0};
    RssiSample history[MAX_RSSI_HISTORY];
    uint8_t historyLen = 0;
    uint8_t historyHead = 0;

    void pushRssi(int8_t r, uint32_t t) {
        history[historyHead] = { r, t };
        historyHead = (historyHead + 1) % MAX_RSSI_HISTORY;
        if (historyLen < MAX_RSSI_HISTORY) historyLen++;
    }
};

struct BleDeviceRecord {
    bool used = false;
    uint8_t addr[6] = {0};
    bool addrIsRandom = false;
    char name[33] = {0};
    int8_t rssi = -127;
    uint32_t firstSeen = 0;
    uint32_t lastSeen = 0;
    uint16_t advCount = 0;
    char manufData[40] = {0};   // hex string, truncated
    uint8_t manufDataLen = 0;
    uint16_t companyId = 0xFFFF;
    char serviceUuids[96] = {0}; // comma-joined short list
    DeviceClass devClass = DeviceClass::UNKNOWN;
    Confidence classConfidence = Confidence::C_NONE;
    bool connectable = false;
    bool paired = false;        // observed via GATT inspection, if authorized
    bool favorite = false;
    bool ignored = false;
    char note[MAX_NOTE_LEN] = {0};
    RssiSample history[MAX_RSSI_HISTORY];
    uint8_t historyLen = 0;
    uint8_t historyHead = 0;

    void pushRssi(int8_t r, uint32_t t) {
        history[historyHead] = { r, t };
        historyHead = (historyHead + 1) % MAX_RSSI_HISTORY;
        if (historyLen < MAX_RSSI_HISTORY) historyLen++;
    }
};

enum class EventSeverity : uint8_t { INFO = 0, NOTICE, WARNING, ALERT };

struct SecurityEvent {
    uint32_t id = 0;
    uint32_t t = 0;
    EventSeverity sev = EventSeverity::INFO;
    RadioType radio = RadioType::RADIO_WIFI;
    char summary[80] = {0};
    char detail[96] = {0};
};
