#pragma once
// SPECTR — global configuration, pin map, and tunables.
// ESP32-C3 SuperMini: no extra hardware required, everything here is
// radio/software only.

#define SPECTR_AP_SSID_PREFIX   "SPECTR-"
#define SPECTR_AP_DEFAULT_PASS  "spectr1234"      // changeable in Settings
#define SPECTR_AP_IP            IPAddress(192, 168, 4, 1)
#define SPECTR_AP_GATEWAY       IPAddress(192, 168, 4, 1)
#define SPECTR_AP_SUBNET        IPAddress(255, 255, 255, 0)
#define SPECTR_HTTP_PORT        80
#define SPECTR_WS_PATH          "/ws"

// Bounded-memory limits. ESP32-C3 has ~400KB usable SRAM; these caps keep
// the device intelligence tables from exhausting heap during long sessions.
#define MAX_WIFI_APS            64
#define MAX_BLE_DEVICES         96
#define MAX_EVENTS              200
#define MAX_RSSI_HISTORY        30     // samples kept per tracked entity
#define MAX_CUSTOM_SIGNATURES   32
#define MAX_NOTE_LEN            96

// Scan cadence (ms). The scheduler in main.cpp round-robins these so Wi-Fi
// scanning, a short management-frame sniff window, and BLE scanning all get
// airtime despite the ESP32-C3's single 2.4GHz radio.
#define WIFI_SCAN_INTERVAL_MS      8000
#define WIFI_SNIFF_WINDOW_MS       2500
#define BLE_SCAN_INTERVAL_MS       6000
#define BLE_SCAN_WINDOW_MS         3000
#define HOUSEKEEPING_INTERVAL_MS   5000
#define DEVICE_STALE_MS            (5UL * 60UL * 1000UL)   // "last seen" aging
#define DEAUTH_BURST_WINDOW_MS     10000
#define DEAUTH_BURST_THRESHOLD     6       // frames in window -> alert

#define NVS_NAMESPACE  "spectr"
// Keep in sync with the top-level VERSION file (CI reads that file for the
// ESP Web Tools manifest; this is the value compiled into the binary).
#define FW_VERSION     "1.0.0"
