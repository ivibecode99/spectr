// SPECTR — WIRELESS SECURITY & INTELLIGENCE
// "See what's transmitting."
// ESP32-C3 SuperMini firmware. See README.md for build/flash instructions
// and docs/ARCHITECTURE.md for how the modules fit together.
#include <Arduino.h>
#include <WiFi.h>
#include "spectr_config.h"
#include "storage.h"
#include "event_manager.h"
#include "device_intel.h"
#include "wifi_scanner.h"
#include "ble_scanner.h"
#include "net_utils.h"
#include "system_manager.h"
#include "web_server.h"

// ---------------- cooperative radio scheduler ----------------
// The ESP32-C3 has one 2.4GHz radio shared by Wi-Fi and BLE. Rather than
// pretend they run simultaneously, SPECTR time-slices: Wi-Fi active scan ->
// short promiscuous sniff window (deauth/probe capture) -> BLE scan ->
// repeat. Each phase is non-blocking so the web server keeps serving
// throughout.
enum class Phase { WIFI_SCAN, WIFI_SNIFF, BLE_SCAN, IDLE };
static Phase g_phase = Phase::IDLE;
static uint32_t g_phaseStart = 0;
static uint32_t g_lastHousekeeping = 0;
static uint32_t g_lastDashboardPush = 0;

static void startAp() {
    auto& s = storage::settings();
    String ssid = s.apSsid[0] ? String(s.apSsid) : (String(SPECTR_AP_SSID_PREFIX) + String((uint32_t)(ESP.getEfuseMac() & 0xFFFF), HEX));
    WiFi.softAPConfig(SPECTR_AP_IP, SPECTR_AP_GATEWAY, SPECTR_AP_SUBNET);
    WiFi.softAP(ssid.c_str(), s.apPassword, s.apChannel, s.apHidden ? 1 : 0);
    g_events.add(EventSeverity::INFO, RadioType::RADIO_WIFI, "SPECTR access point started", ssid.c_str());
}

void setup() {
    Serial.begin(115200);
    delay(300);
    Serial.println("\nSPECTR " FW_VERSION " booting...");

    g_events.begin();
    storage::begin();
    device_intel::begin();
    wifi_scanner::begin();
    ble_scanner::begin();
    net_utils::begin();
    system_manager::begin();

    startAp();
    web_server::begin();

    if (storage::settings().uplinkSsid[0]) {
        net_utils::uplinkConnect(); // best-effort; tools report if it fails
    }

    g_events.add(EventSeverity::INFO, RadioType::RADIO_WIFI, "SPECTR ready", "WebUI at http://192.168.4.1");
    Serial.println("Ready. WebUI: http://192.168.4.1");

    g_phase = Phase::WIFI_SCAN;
    g_phaseStart = millis();
}

static void runScheduler() {
    if (!storage::settings().monitoringEnabled) return;
    uint32_t now = millis();

    switch (g_phase) {
        case Phase::WIFI_SCAN:
            if (!wifi_scanner::scanInProgress()) wifi_scanner::startScan();
            wifi_scanner::pollScan();
            if (!wifi_scanner::scanInProgress()) {
                g_phase = Phase::WIFI_SNIFF;
                g_phaseStart = now;
                wifi_scanner::startSniffWindow();
            }
            break;

        case Phase::WIFI_SNIFF:
            wifi_scanner::sniffActive(); // also advances channel hop
            if (now - g_phaseStart > WIFI_SNIFF_WINDOW_MS) {
                wifi_scanner::stopSniffWindow();
                g_phase = Phase::BLE_SCAN;
                g_phaseStart = now;
                ble_scanner::startScanWindow();
            }
            break;

        case Phase::BLE_SCAN:
            if (!ble_scanner::scanActive() || (now - g_phaseStart > BLE_SCAN_WINDOW_MS + 500)) {
                ble_scanner::stopScanWindow();
                g_phase = Phase::IDLE;
                g_phaseStart = now;
            }
            break;

        case Phase::IDLE:
            // Brief rest between cycles so the web server/HTTP stack get
            // uncontended CPU time for a moment.
            if (now - g_phaseStart > 400) {
                g_phase = Phase::WIFI_SCAN;
                g_phaseStart = now;
            }
            break;
    }
}

void loop() {
    runScheduler();
    web_server::loop();

    uint32_t now = millis();
    if (now - g_lastHousekeeping > HOUSEKEEPING_INTERVAL_MS) {
        g_lastHousekeeping = now;
        wifi_scanner::housekeeping();
        ble_scanner::housekeeping();
    }
    if (now - g_lastDashboardPush > 2000) {
        g_lastDashboardPush = now;
        web_server::broadcastDashboard();
    }
}
