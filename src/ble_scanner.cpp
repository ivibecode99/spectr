#include "ble_scanner.h"
#include "spectr_config.h"
#include "oui_database.h"
#include "device_intel.h"
#include "event_manager.h"
#include <NimBLEDevice.h>

namespace ble_scanner {

static BleDeviceRecord g_devs[MAX_BLE_DEVICES];
static NimBLEScan* g_scan = nullptr;
static bool g_active = false;

static int findIndex(const uint8_t addr[6]) {
    for (int i = 0; i < MAX_BLE_DEVICES; i++) {
        if (g_devs[i].used && memcmp(g_devs[i].addr, addr, 6) == 0) return i;
    }
    return -1;
}

static int allocSlot(const uint8_t addr[6]) {
    int idx = findIndex(addr);
    if (idx >= 0) return idx;
    for (int i = 0; i < MAX_BLE_DEVICES; i++) if (!g_devs[i].used) return i;
    int oldest = 0;
    for (int i = 1; i < MAX_BLE_DEVICES; i++) {
        if (g_devs[i].lastSeen < g_devs[oldest].lastSeen) oldest = i;
    }
    g_devs[oldest] = BleDeviceRecord{};
    return oldest;
}

class ScanCallbacks : public NimBLEAdvertisedDeviceCallbacks {
    void onResult(NimBLEAdvertisedDevice* adv) override {
        uint8_t addr[6];
        const uint8_t* src = adv->getAddress().getNative();
        // NimBLE stores the native address little-endian; normalize to
        // standard display order (most-significant octet first), matching
        // NimBLEAddress::toString()'s own byte order and the Wi-Fi side.
        for (int i = 0; i < 6; i++) addr[i] = src[5 - i];

        uint32_t now = millis();
        int idx = allocSlot(addr);
        BleDeviceRecord& d = g_devs[idx];
        bool isNew = !d.used;
        if (isNew) {
            d.used = true;
            memcpy(d.addr, addr, 6);
            d.firstSeen = now;
        }
        d.addrIsRandom = (adv->getAddress().getType() != BLE_ADDR_PUBLIC);
        d.rssi = (int8_t)adv->getRSSI();
        d.lastSeen = now;
        d.advCount++;
        d.connectable = adv->isConnectable();
        d.pushRssi(d.rssi, now);

        if (adv->haveName()) {
            std::string nm = adv->getName();
            strncpy(d.name, nm.c_str(), sizeof(d.name) - 1);
        }

        d.companyId = 0xFFFF;
        d.manufDataLen = 0;
        d.manufData[0] = 0;
        if (adv->haveManufacturerData()) {
            std::string md = adv->getManufacturerData();
            if (md.size() >= 2) {
                d.companyId = (uint8_t)md[0] | ((uint8_t)md[1] << 8);
            }
            size_t n = min(md.size(), (size_t)(sizeof(d.manufData) / 2 - 1));
            for (size_t i = 0; i < n; i++) {
                snprintf(d.manufData + i * 2, 3, "%02x", (uint8_t)md[i]);
            }
            d.manufDataLen = n;
        }

        d.serviceUuids[0] = 0;
        size_t cnt = adv->getServiceUUIDCount();
        String joined;
        for (size_t i = 0; i < cnt; i++) {
            if (i) joined += ",";
            joined += adv->getServiceUUID(i).toString().c_str();
            if (joined.length() > sizeof(d.serviceUuids) - 20) break;
        }
        strncpy(d.serviceUuids, joined.c_str(), sizeof(d.serviceUuids) - 1);

        device_intel::classifyBle(d);

        if (isNew) {
            char detail[96];
            snprintf(detail, sizeof(detail), "%s  %ddBm  %s",
                      d.name[0] ? d.name : "(no name)", d.rssi,
                      device_intel::classToString(d.devClass));
            g_events.add(EventSeverity::INFO, RadioType::RADIO_BLE, "New BLE device observed", detail);
        }
    }

};

static ScanCallbacks g_callbacks;

// NimBLE 1.4's async start() takes a plain function pointer, not a
// std::function/lambda-with-capture, so scan-end just flips this flag;
// main.cpp's scheduler polls scanActive() rather than waiting on a promise.
static void onScanComplete(NimBLEScanResults results) {
    g_active = false;
}

void begin() {
    for (auto& d : g_devs) d = BleDeviceRecord{};
    NimBLEDevice::init("");
    NimBLEDevice::setPower(ESP_PWR_LVL_P3);
    g_scan = NimBLEDevice::getScan();
    g_scan->setAdvertisedDeviceCallbacks(&g_callbacks, false /*wantDuplicates*/);
    g_scan->setActiveScan(true);
    g_scan->setInterval(97);
    g_scan->setWindow(37);
    g_scan->setMaxResults(0); // we store/dedupe ourselves; don't let NimBLE also buffer
}

void startScanWindow() {
    if (g_active) return;
    g_active = true;
    g_scan->start(BLE_SCAN_WINDOW_MS / 1000, onScanComplete, false /*is_continue*/);
}

void stopScanWindow() {
    if (!g_active) return;
    g_scan->stop();
    g_active = false;
}

bool scanActive() { return g_active; }

size_t deviceCount() {
    size_t n = 0;
    for (auto& d : g_devs) if (d.used) n++;
    return n;
}

bool getDevice(size_t index, BleDeviceRecord& out) {
    size_t n = 0;
    for (auto& d : g_devs) {
        if (!d.used) continue;
        if (n == index) { out = d; return true; }
        n++;
    }
    return false;
}

bool findDeviceByAddr(const uint8_t addr[6], BleDeviceRecord& out) {
    int idx = findIndex(addr);
    if (idx < 0) return false;
    out = g_devs[idx];
    return true;
}

static String macStr(const uint8_t m[6]) {
    char b[18];
    snprintf(b, sizeof(b), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
    return String(b);
}

String deviceToJson(const BleDeviceRecord& d) {
    String out = "{";
    out += "\"addr\":\"" + macStr(d.addr) + "\"";
    out += ",\"addrRandom\":" + String(d.addrIsRandom ? "true" : "false");
    out += ",\"name\":\"" + String(d.name) + "\"";
    out += ",\"rssi\":" + String(d.rssi);
    out += ",\"firstSeen\":" + String(d.firstSeen);
    out += ",\"lastSeen\":" + String(d.lastSeen);
    out += ",\"advCount\":" + String(d.advCount);
    out += ",\"companyId\":" + String(d.companyId);
    out += ",\"manufData\":\"" + String(d.manufData) + "\"";
    out += ",\"serviceUuids\":\"" + String(d.serviceUuids) + "\"";
    out += ",\"connectable\":" + String(d.connectable ? "true" : "false");
    out += ",\"class\":\"" + String(device_intel::classToString(d.devClass)) + "\"";
    out += ",\"confidence\":\"" + String(device_intel::confidenceToString(d.classConfidence)) + "\"";
    out += ",\"favorite\":" + String(d.favorite ? "true" : "false");
    out += ",\"ignored\":" + String(d.ignored ? "true" : "false");
    out += ",\"note\":\"" + String(d.note) + "\"";
    out += ",\"rssiHistory\":[";
    for (uint8_t i = 0; i < d.historyLen; i++) {
        if (i) out += ",";
        uint8_t idx = (d.historyHead + MAX_RSSI_HISTORY - d.historyLen + i) % MAX_RSSI_HISTORY;
        out += String(d.history[idx].rssi);
    }
    out += "]}";
    return out;
}

String devicesToJson() {
    String out = "[";
    bool first = true;
    for (auto& d : g_devs) {
        if (!d.used) continue;
        if (!first) out += ",";
        first = false;
        out += deviceToJson(d);
    }
    out += "]";
    return out;
}

uint16_t trackerSuspectCount() {
    uint16_t n = 0;
    for (auto& d : g_devs) {
        if (!d.used) continue;
        if (d.devClass == DeviceClass::APPLE_AIRTAG || d.devClass == DeviceClass::TILE_TRACKER ||
            d.devClass == DeviceClass::SAMSUNG_SMARTTAG) n++;
    }
    return n;
}

bool setFavorite(const uint8_t addr[6], bool fav) {
    int idx = findIndex(addr);
    if (idx < 0) return false;
    g_devs[idx].favorite = fav;
    return true;
}

bool setIgnored(const uint8_t addr[6], bool ignored) {
    int idx = findIndex(addr);
    if (idx < 0) return false;
    g_devs[idx].ignored = ignored;
    return true;
}

bool setNote(const uint8_t addr[6], const char* note) {
    int idx = findIndex(addr);
    if (idx < 0) return false;
    strncpy(g_devs[idx].note, note, sizeof(g_devs[idx].note) - 1);
    return true;
}

void clearAll() {
    for (auto& d : g_devs) d = BleDeviceRecord{};
}

void housekeeping() {
    uint32_t now = millis();
    for (auto& d : g_devs) {
        if (d.used && (now - d.lastSeen) > (DEVICE_STALE_MS * 3)) {
            d = BleDeviceRecord{};
        }
    }
}

} // namespace ble_scanner
