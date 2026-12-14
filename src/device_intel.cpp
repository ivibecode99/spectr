#include "device_intel.h"
#include "oui_database.h"
#include "storage.h"
#include <ctype.h>

namespace device_intel {

static CustomSignature g_custom[MAX_CUSTOM_SIGNATURES];

static bool containsCI(const char* haystack, const char* needle) {
    if (!needle || !needle[0]) return false;
    String h = haystack; h.toLowerCase();
    String n = needle; n.toLowerCase();
    return h.indexOf(n) >= 0;
}

void begin() {
    for (auto& s : g_custom) s.used = false;
    storage::loadCustomSignatures(g_custom, MAX_CUSTOM_SIGNATURES);
}

// ---------------- Wi-Fi classification ----------------
void classifyWifiAp(WifiApRecord& ap) {
    // Custom user signatures take priority.
    for (auto& s : g_custom) {
        if (!s.used || s.radio != RadioType::RADIO_WIFI) continue;
        bool nameHit = s.matchSubstr[0] && containsCI(ap.ssid, s.matchSubstr);
        bool ouiHit = s.hasOui && ap.bssid[0] == s.matchOui[0] && ap.bssid[1] == s.matchOui[1] && ap.bssid[2] == s.matchOui[2];
        if (nameHit || ouiHit) {
            ap.devClass = DeviceClass::CUSTOM_SIGNATURE;
            ap.classConfidence = Confidence::C_HIGH;
            return;
        }
    }

    if (ap.hidden) {
        ap.devClass = DeviceClass::WIFI_HIDDEN;
        ap.classConfidence = Confidence::C_HIGH; // "hidden" itself is a direct observation, not a guess
    }

    const char* vendor = oui_lookup(ap.bssid);

    // Known wireless-security tooling often ships with a recognizable
    // default/demo SSID. These are keyword heuristics only — a renamed
    // device will not match, and a legitimate network that happens to share
    // a word will produce a false positive. Always surfaced as "suspicion",
    // never "confirmed".
    struct { const char* kw; DeviceClass cls; } kwTable[] = {
        {"pineapple", DeviceClass::WIFI_PINEAPPLE},
        {"pwnagotchi", DeviceClass::PWNAGOTCHI},
        {"flipper", DeviceClass::FLIPPER_ZERO},
    };
    for (auto& k : kwTable) {
        if (containsCI(ap.ssid, k.kw)) {
            ap.devClass = k.cls;
            ap.classConfidence = Confidence::C_MEDIUM;
            return;
        }
    }

    if (vendor && containsCI(vendor, "espressif")) {
        // An Espressif-OUI access point that is open/WEP and not a typical
        // consumer router SSID pattern is plausibly a hobbyist ESP32 tool
        // (captive-portal demo, another SPECTR unit, a Marauder-style
        // device, etc) rather than a commercial AP.
        ap.devClass = DeviceClass::ESP32_DEVICE;
        ap.classConfidence = (ap.encType == 0 /* OPEN */) ? Confidence::C_MEDIUM : Confidence::C_LOW;
        return;
    }

    if (!ap.hidden) {
        ap.devClass = DeviceClass::WIFI_ROUTER;
        if (ap.classConfidence == Confidence::C_NONE) ap.classConfidence = Confidence::C_LOW;
    }
}

// ---------------- BLE classification ----------------
// Company IDs from the Bluetooth SIG assigned-numbers list.
static const uint16_t CID_APPLE   = 0x004C;
static const uint16_t CID_SAMSUNG = 0x0075;
static const uint16_t CID_GOOGLE  = 0x00E0;
static const uint16_t CID_MICROSOFT = 0x0006;
static const uint16_t CID_TILE_INC  = 0x00C4;

void classifyBle(BleDeviceRecord& dev) {
    for (auto& s : g_custom) {
        if (!s.used || s.radio != RadioType::RADIO_BLE) continue;
        bool nameHit = s.matchSubstr[0] && containsCI(dev.name, s.matchSubstr);
        bool ouiHit = s.hasOui && !oui_is_randomized(dev.addr) &&
                      dev.addr[0] == s.matchOui[0] && dev.addr[1] == s.matchOui[1] && dev.addr[2] == s.matchOui[2];
        if (nameHit || ouiHit) {
            dev.devClass = DeviceClass::CUSTOM_SIGNATURE;
            dev.classConfidence = Confidence::C_HIGH;
            return;
        }
    }

    // Name-based hints first — a device choosing to advertise its name is a
    // direct (if spoofable) observation.
    struct { const char* kw; DeviceClass cls; } nameTable[] = {
        {"flipper", DeviceClass::FLIPPER_ZERO},
        {"pwnagotchi", DeviceClass::PWNAGOTCHI},
        {"esp32", DeviceClass::ESP32_DEVICE},
        {"airtag", DeviceClass::APPLE_AIRTAG},
        {"tile", DeviceClass::TILE_TRACKER},
        {"smarttag", DeviceClass::SAMSUNG_SMARTTAG},
        {"galaxy buds", DeviceClass::AUDIO_ACCESSORY},
        {"airpods", DeviceClass::AUDIO_ACCESSORY},
        {"camera", DeviceClass::CAMERA},
        {"ring", DeviceClass::CAMERA},
        {"nest cam", DeviceClass::CAMERA},
        {"glasses", DeviceClass::SMART_GLASSES},
        {"ray-ban meta", DeviceClass::SMART_GLASSES},
    };
    for (auto& n : nameTable) {
        if (containsCI(dev.name, n.kw)) {
            dev.devClass = n.cls;
            dev.classConfidence = Confidence::C_MEDIUM;
            return;
        }
    }

    // Manufacturer-data heuristics. These look at the Bluetooth SIG company
    // ID and, where publicly documented, the first payload byte(s) that
    // identify Apple's "Find My" offline-finding advertisement shape (the
    // mechanism AirTags use). This mirrors publicly documented, widely
    // reverse-engineered behavior (e.g. the OpenHaystack project) and is
    // still only ever reported as a *suspected* tracker, never confirmed —
    // many Apple accessories share the same company ID without being
    // location trackers.
    if (dev.companyId == CID_APPLE) {
        if (dev.manufDataLen >= 2) {
            // byte[0] after the 2-byte company ID: 0x12 == "Find My" type.
            uint8_t firstByte = 0;
            if (sscanf(dev.manufData, "%2hhx", &firstByte) == 1 && firstByte == 0x12) {
                dev.devClass = DeviceClass::APPLE_AIRTAG;
                dev.classConfidence = Confidence::C_MEDIUM;
                return;
            }
        }
        dev.devClass = DeviceClass::PHONE_OR_LAPTOP; // generic "an Apple device"
        dev.classConfidence = Confidence::C_LOW;
        return;
    }

    if (dev.companyId == CID_SAMSUNG) {
        dev.devClass = DeviceClass::SAMSUNG_SMARTTAG;
        dev.classConfidence = Confidence::C_LOW; // Samsung's own phones/buds also use this CID
        return;
    }

    if (dev.companyId == CID_TILE_INC) {
        dev.devClass = DeviceClass::TILE_TRACKER;
        dev.classConfidence = Confidence::C_MEDIUM;
        return;
    }

    if (dev.companyId == CID_GOOGLE || dev.companyId == CID_MICROSOFT) {
        dev.devClass = DeviceClass::PHONE_OR_LAPTOP;
        dev.classConfidence = Confidence::C_LOW;
        return;
    }

    // Service-UUID hints: Nordic UART Service is the de-facto BLE serial
    // link used by Flipper Zero, many ESP32 projects, and assorted dev
    // boards — a solid but non-exclusive signal.
    if (containsCI(dev.serviceUuids, "6e400001")) {
        if (dev.devClass == DeviceClass::UNKNOWN) {
            dev.devClass = DeviceClass::ESP32_DEVICE;
            dev.classConfidence = Confidence::C_LOW;
        }
        return;
    }

    if (!oui_is_randomized(dev.addr)) {
        const char* vendor = oui_lookup(dev.addr);
        if (vendor) {
            if (containsCI(vendor, "espressif")) {
                dev.devClass = DeviceClass::ESP32_DEVICE;
                dev.classConfidence = Confidence::C_LOW;
                return;
            }
            dev.devClass = DeviceClass::IOT_DEVICE;
            dev.classConfidence = Confidence::C_LOW;
            return;
        }
    }

    dev.devClass = DeviceClass::UNKNOWN;
    dev.classConfidence = Confidence::C_NONE;
}

const char* classToString(DeviceClass c) {
    switch (c) {
        case DeviceClass::WIFI_ROUTER: return "Wi-Fi Access Point";
        case DeviceClass::WIFI_HIDDEN: return "Hidden Wi-Fi AP";
        case DeviceClass::FLIPPER_ZERO: return "Suspected Flipper Zero";
        case DeviceClass::ESP32_DEVICE: return "Suspected ESP32 Device";
        case DeviceClass::PWNAGOTCHI: return "Suspected Pwnagotchi";
        case DeviceClass::WIFI_PINEAPPLE: return "Suspected Wi-Fi Pineapple";
        case DeviceClass::APPLE_AIRTAG: return "Suspected Apple AirTag";
        case DeviceClass::TILE_TRACKER: return "Suspected Tile Tracker";
        case DeviceClass::SAMSUNG_SMARTTAG: return "Suspected Samsung SmartTag";
        case DeviceClass::IOT_DEVICE: return "IoT Device";
        case DeviceClass::SMART_HOME: return "Smart Home Device";
        case DeviceClass::CAMERA: return "Suspected Camera";
        case DeviceClass::SMART_GLASSES: return "Suspected Smart Glasses";
        case DeviceClass::PHONE_OR_LAPTOP: return "Phone / Laptop";
        case DeviceClass::AUDIO_ACCESSORY: return "Audio Accessory";
        case DeviceClass::WEARABLE: return "Wearable";
        case DeviceClass::CUSTOM_SIGNATURE: return "Custom Signature Match";
        default: return "Unknown";
    }
}

const char* confidenceToString(Confidence c) {
    switch (c) {
        case Confidence::C_HIGH: return "high";
        case Confidence::C_MEDIUM: return "medium";
        case Confidence::C_LOW: return "low";
        default: return "none";
    }
}

bool addCustomSignature(const CustomSignature& sig) {
    for (auto& s : g_custom) {
        if (!s.used) {
            s = sig;
            s.used = true;
            storage::saveCustomSignatures(g_custom, MAX_CUSTOM_SIGNATURES);
            return true;
        }
    }
    return false; // table full
}

bool removeCustomSignature(size_t index) {
    if (index >= MAX_CUSTOM_SIGNATURES || !g_custom[index].used) return false;
    g_custom[index] = CustomSignature{};
    storage::saveCustomSignatures(g_custom, MAX_CUSTOM_SIGNATURES);
    return true;
}

size_t listCustomSignatures(CustomSignature* out, size_t max) {
    size_t n = 0;
    for (auto& s : g_custom) {
        if (s.used && n < max) out[n++] = s;
    }
    return n;
}

String customSignaturesToJson() {
    String out = "[";
    bool first = true;
    for (size_t i = 0; i < MAX_CUSTOM_SIGNATURES; i++) {
        if (!g_custom[i].used) continue;
        if (!first) out += ",";
        first = false;
        char ouiStr[10];
        snprintf(ouiStr, sizeof(ouiStr), "%02X:%02X:%02X", g_custom[i].matchOui[0], g_custom[i].matchOui[1], g_custom[i].matchOui[2]);
        out += "{\"index\":" + String(i);
        out += ",\"label\":\"" + String(g_custom[i].label) + "\"";
        out += ",\"matchSubstr\":\"" + String(g_custom[i].matchSubstr) + "\"";
        out += ",\"hasOui\":" + String(g_custom[i].hasOui ? "true" : "false");
        out += ",\"oui\":\"" + String(ouiStr) + "\"";
        out += ",\"radio\":\"" + String(g_custom[i].radio == RadioType::RADIO_WIFI ? "wifi" : "ble") + "\"}";
    }
    out += "]";
    return out;
}

} // namespace device_intel
