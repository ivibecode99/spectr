#include "wifi_scanner.h"
#include "spectr_config.h"
#include "oui_database.h"
#include "device_intel.h"
#include "event_manager.h"
#include "storage.h"
#include <WiFi.h>
#include <esp_wifi.h>

namespace wifi_scanner {

static WifiApRecord g_aps[MAX_WIFI_APS];
static bool g_scanInProgress = false;
static bool g_sniffing = false;
static uint32_t g_probeRequestCount = 0;
static uint32_t g_totalDeauthSeen = 0;

// ---------------- table helpers ----------------
static int findIndex(const uint8_t bssid[6]) {
    for (int i = 0; i < MAX_WIFI_APS; i++) {
        if (g_aps[i].used && memcmp(g_aps[i].bssid, bssid, 6) == 0) return i;
    }
    return -1;
}

static int allocSlot(const uint8_t bssid[6]) {
    int idx = findIndex(bssid);
    if (idx >= 0) return idx;
    for (int i = 0; i < MAX_WIFI_APS; i++) {
        if (!g_aps[i].used) return i;
    }
    // Table full: evict the stalest entry (oldest lastSeen) rather than
    // silently dropping new observations — bounded memory, graceful aging.
    int oldest = 0;
    for (int i = 1; i < MAX_WIFI_APS; i++) {
        if (g_aps[i].lastSeen < g_aps[oldest].lastSeen) oldest = i;
    }
    g_aps[oldest] = WifiApRecord{};
    return oldest;
}

// Evil-twin / duplicate heuristic: another AP with the same SSID but a
// different BSSID and/or different security level. Legit enterprise/mesh
// deployments do this too, so SPECTR only ever labels this a *suspicion*.
static void reEvaluateDuplicates() {
    for (int i = 0; i < MAX_WIFI_APS; i++) {
        if (!g_aps[i].used || g_aps[i].ssid[0] == 0) continue;
        g_aps[i].duplicateSuspect = false;
        g_aps[i].evilTwinSuspect = false;
        for (int j = 0; j < MAX_WIFI_APS; j++) {
            if (i == j || !g_aps[j].used || g_aps[j].ssid[0] == 0) continue;
            if (strcmp(g_aps[i].ssid, g_aps[j].ssid) == 0 &&
                memcmp(g_aps[i].bssid, g_aps[j].bssid, 6) != 0) {
                g_aps[i].duplicateSuspect = true;
                if (g_aps[i].encType != g_aps[j].encType) {
                    g_aps[i].evilTwinSuspect = true;
                }
            }
        }
    }
}

// ---------------- active scanning ----------------
void begin() {
    for (auto& ap : g_aps) ap = WifiApRecord{};
    WiFi.mode(WIFI_AP_STA);
}

void startScan() {
    if (g_scanInProgress) return;
    WiFi.scanNetworks(true /*async*/, true /*show hidden*/, false, 300);
    g_scanInProgress = true;
}

bool scanInProgress() { return g_scanInProgress; }

void pollScan() {
    if (!g_scanInProgress) return;
    int16_t n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;
    if (n == WIFI_SCAN_FAILED) { g_scanInProgress = false; return; }

    uint32_t now = millis();
    for (int16_t i = 0; i < n; i++) {
        uint8_t* bssid = WiFi.BSSID(i);
        if (!bssid) continue;
        int idx = allocSlot(bssid);
        WifiApRecord& ap = g_aps[idx];
        bool isNew = !ap.used;

        if (isNew) {
            ap.used = true;
            memcpy(ap.bssid, bssid, 6);
            ap.firstSeen = now;
        }
        String ssid = WiFi.SSID(i);
        ap.hidden = ssid.length() == 0;
        if (!ap.hidden) {
            strncpy(ap.ssid, ssid.c_str(), sizeof(ap.ssid) - 1);
        }
        ap.channel = WiFi.channel(i);
        ap.rssi = (int8_t)WiFi.RSSI(i);
        ap.encType = (uint8_t)WiFi.encryptionType(i);
        ap.lastSeen = now;
        ap.pushRssi(ap.rssi, now);

        device_intel::classifyWifiAp(ap);

        if (isNew) {
            char detail[96];
            snprintf(detail, sizeof(detail), "%s  ch%u  %ddBm", ap.hidden ? "(hidden)" : ap.ssid, ap.channel, ap.rssi);
            g_events.add(EventSeverity::INFO, RadioType::RADIO_WIFI, "New Wi-Fi AP observed", detail);
        }
    }
    reEvaluateDuplicates();
    WiFi.scanDelete();
    g_scanInProgress = false;
}

// ---------------- promiscuous management-frame sniffing ----------------
// Minimal 802.11 MAC header field offsets within the promiscuous payload.
struct Ieee80211Hdr {
    uint16_t frameCtrl;
    uint16_t duration;
    uint8_t addr1[6]; // RA/DA
    uint8_t addr2[6]; // TA/SA
    uint8_t addr3[6]; // BSSID (usually)
};

static void IRAM_ATTR promiscuousCb(void* buf, wifi_promiscuous_pkt_type_t type) {
    if (type != WIFI_PKT_MGMT) return;
    auto* pkt = (wifi_promiscuous_pkt_t*)buf;
    if (pkt->rx_ctrl.sig_len < sizeof(Ieee80211Hdr)) return;
    auto* hdr = (Ieee80211Hdr*)pkt->payload;

    uint8_t frameType = (hdr->frameCtrl >> 2) & 0x03;
    uint8_t subtype = (hdr->frameCtrl >> 4) & 0x0F;
    if (frameType != 0) return; // management frames only

    uint32_t now = millis();

    if (subtype == 0x0C /*deauth*/ || subtype == 0x0A /*disassoc*/) {
        int idx = findIndex(hdr->addr2);
        if (idx < 0) idx = findIndex(hdr->addr1); // some drivers swap TA for broadcast deauths
        g_totalDeauthSeen++;
        if (idx >= 0) {
            WifiApRecord& ap = g_aps[idx];
            ap.deauthCount++;
            if (now - ap.deauthWindowStart > DEAUTH_BURST_WINDOW_MS) {
                ap.deauthWindowStart = now;
                ap.deauthInWindow = 0;
            }
            ap.deauthInWindow++;
            if (ap.deauthInWindow >= DEAUTH_BURST_THRESHOLD && !ap.deauthAlert) {
                ap.deauthAlert = true;
                char detail[96];
                snprintf(detail, sizeof(detail), "%u deauth/disassoc frames in %us near \"%s\"",
                          ap.deauthInWindow, DEAUTH_BURST_WINDOW_MS / 1000, ap.hidden ? "(hidden)" : ap.ssid);
                g_events.add(EventSeverity::ALERT, RadioType::RADIO_WIFI, "Deauth burst detected", detail);
            }
        }
    } else if (subtype == 0x08 /*beacon*/) {
        int idx = findIndex(hdr->addr3);
        if (idx >= 0) g_aps[idx].beaconCount++;
    } else if (subtype == 0x05 /*probe response*/) {
        int idx = findIndex(hdr->addr2);
        if (idx >= 0) g_aps[idx].probeRespCount++;
    } else if (subtype == 0x04 /*probe request*/) {
        g_probeRequestCount++;
    }
}

static uint8_t g_sniffChannel = 1;

void startSniffWindow() {
    g_sniffing = true;
    g_sniffChannel = 1;
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_promiscuous_rx_cb(&promiscuousCb);
    esp_wifi_set_channel(g_sniffChannel, WIFI_SECOND_CHAN_NONE);
}

// Called repeatedly during the sniff window by the scheduler to hop
// channels (1-13) so we observe traffic beyond whatever channel the AP
// interface happened to be parked on.
static uint32_t g_lastHop = 0;
void stopSniffWindow() {
    esp_wifi_set_promiscuous(false);
    g_sniffing = false;
}

bool sniffActive() {
    if (g_sniffing) {
        uint32_t now = millis();
        if (now - g_lastHop > 300) {
            g_lastHop = now;
            g_sniffChannel = (g_sniffChannel % 13) + 1;
            esp_wifi_set_channel(g_sniffChannel, WIFI_SECOND_CHAN_NONE);
        }
    }
    return g_sniffing;
}

// ---------------- accessors ----------------
size_t apCount() {
    size_t n = 0;
    for (auto& ap : g_aps) if (ap.used) n++;
    return n;
}

bool getAp(size_t index, WifiApRecord& out) {
    size_t n = 0;
    for (auto& ap : g_aps) {
        if (!ap.used) continue;
        if (n == index) { out = ap; return true; }
        n++;
    }
    return false;
}

bool findApByBssid(const uint8_t bssid[6], WifiApRecord& out) {
    int idx = findIndex(bssid);
    if (idx < 0) return false;
    out = g_aps[idx];
    return true;
}

static String macStr(const uint8_t m[6]) {
    char b[18];
    snprintf(b, sizeof(b), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
    return String(b);
}

String apToJson(const WifiApRecord& ap) {
    String out = "{";
    out += "\"bssid\":\"" + macStr(ap.bssid) + "\"";
    out += ",\"ssid\":\"" + String(ap.hidden ? "" : ap.ssid) + "\"";
    out += ",\"hidden\":" + String(ap.hidden ? "true" : "false");
    out += ",\"channel\":" + String(ap.channel);
    out += ",\"rssi\":" + String(ap.rssi);
    out += ",\"encType\":" + String(ap.encType);
    const char* vendor = oui_lookup(ap.bssid);
    out += ",\"vendor\":\"" + String(vendor ? vendor : "") + "\"";
    out += ",\"firstSeen\":" + String(ap.firstSeen);
    out += ",\"lastSeen\":" + String(ap.lastSeen);
    out += ",\"beaconCount\":" + String(ap.beaconCount);
    out += ",\"probeRespCount\":" + String(ap.probeRespCount);
    out += ",\"deauthCount\":" + String(ap.deauthCount);
    out += ",\"deauthAlert\":" + String(ap.deauthAlert ? "true" : "false");
    out += ",\"evilTwinSuspect\":" + String(ap.evilTwinSuspect ? "true" : "false");
    out += ",\"duplicateSuspect\":" + String(ap.duplicateSuspect ? "true" : "false");
    out += ",\"class\":\"" + String(device_intel::classToString(ap.devClass)) + "\"";
    out += ",\"confidence\":\"" + String(device_intel::confidenceToString(ap.classConfidence)) + "\"";
    out += ",\"favorite\":" + String(ap.favorite ? "true" : "false");
    out += ",\"ignored\":" + String(ap.ignored ? "true" : "false");
    out += ",\"note\":\"" + String(ap.note) + "\"";
    out += ",\"rssiHistory\":[";
    for (uint8_t i = 0; i < ap.historyLen; i++) {
        if (i) out += ",";
        uint8_t idx = (ap.historyHead + MAX_RSSI_HISTORY - ap.historyLen + i) % MAX_RSSI_HISTORY;
        out += String(ap.history[idx].rssi);
    }
    out += "]}";
    return out;
}

String apsToJson() {
    String out = "[";
    bool first = true;
    for (auto& ap : g_aps) {
        if (!ap.used) continue;
        if (!first) out += ",";
        first = false;
        out += apToJson(ap);
    }
    out += "]";
    return out;
}

void channelCongestion(uint16_t outPerChannel[14]) {
    for (int i = 0; i < 14; i++) outPerChannel[i] = 0;
    for (auto& ap : g_aps) {
        if (ap.used && ap.channel >= 1 && ap.channel <= 13) outPerChannel[ap.channel]++;
    }
}

uint16_t hiddenApCount() {
    uint16_t n = 0;
    for (auto& ap : g_aps) if (ap.used && ap.hidden) n++;
    return n;
}

uint16_t evilTwinSuspectCount() {
    uint16_t n = 0;
    for (auto& ap : g_aps) if (ap.used && ap.evilTwinSuspect) n++;
    return n;
}

bool setFavorite(const uint8_t bssid[6], bool fav) {
    int idx = findIndex(bssid);
    if (idx < 0) return false;
    g_aps[idx].favorite = fav;
    return true;
}

bool setIgnored(const uint8_t bssid[6], bool ignored) {
    int idx = findIndex(bssid);
    if (idx < 0) return false;
    g_aps[idx].ignored = ignored;
    return true;
}

bool setNote(const uint8_t bssid[6], const char* note) {
    int idx = findIndex(bssid);
    if (idx < 0) return false;
    strncpy(g_aps[idx].note, note, sizeof(g_aps[idx].note) - 1);
    return true;
}

void clearAll() {
    for (auto& ap : g_aps) ap = WifiApRecord{};
    g_probeRequestCount = 0;
    g_totalDeauthSeen = 0;
}

void housekeeping() {
    uint32_t now = millis();
    for (auto& ap : g_aps) {
        if (ap.used && (now - ap.lastSeen) > (DEVICE_STALE_MS * 3)) {
            // Long-gone APs are freed rather than kept forever.
            ap = WifiApRecord{};
        }
    }
}

} // namespace wifi_scanner
