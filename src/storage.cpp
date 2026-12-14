#include "storage.h"
#include <Preferences.h>
#include <ArduinoJson.h>
#include "spectr_config.h"

static Preferences g_prefs;
static SpectrSettings g_settings;

namespace storage {

void begin() {
    g_prefs.begin(NVS_NAMESPACE, false);
    char buf[64];

    g_prefs.getString("apSsid", buf, sizeof(buf));
    strncpy(g_settings.apSsid, buf, sizeof(g_settings.apSsid) - 1);
    g_prefs.getString("apPass", buf, sizeof(buf));
    if (strlen(buf)) strncpy(g_settings.apPassword, buf, sizeof(g_settings.apPassword) - 1);
    g_prefs.getString("uiPass", buf, sizeof(buf));
    strncpy(g_settings.webUiPassword, buf, sizeof(g_settings.webUiPassword) - 1);
    g_prefs.getString("upSsid", buf, sizeof(buf));
    strncpy(g_settings.uplinkSsid, buf, sizeof(g_settings.uplinkSsid) - 1);
    g_prefs.getString("upPass", buf, sizeof(buf));
    strncpy(g_settings.uplinkPassword, buf, sizeof(g_settings.uplinkPassword) - 1);

    g_settings.apChannel = g_prefs.getUChar("apChan", 6);
    g_settings.apHidden = g_prefs.getBool("apHidden", false);
    g_settings.wifiScanIntervalMs = g_prefs.getUShort("wifiInt", WIFI_SCAN_INTERVAL_MS);
    g_settings.bleScanIntervalMs = g_prefs.getUShort("bleInt", BLE_SCAN_INTERVAL_MS);
    g_settings.monitoringEnabled = g_prefs.getBool("monEn", true);
    g_settings.alertOnNewWifi = g_prefs.getBool("alWifi", true);
    g_settings.alertOnNewBle = g_prefs.getBool("alBle", true);
    g_settings.alertOnDeauth = g_prefs.getBool("alDeauth", true);
    g_settings.alertOnDeviceGone = g_prefs.getBool("alGone", false);
}

SpectrSettings& settings() { return g_settings; }

void save() {
    g_prefs.putString("apSsid", g_settings.apSsid);
    g_prefs.putString("apPass", g_settings.apPassword);
    g_prefs.putString("uiPass", g_settings.webUiPassword);
    g_prefs.putString("upSsid", g_settings.uplinkSsid);
    g_prefs.putString("upPass", g_settings.uplinkPassword);
    g_prefs.putUChar("apChan", g_settings.apChannel);
    g_prefs.putBool("apHidden", g_settings.apHidden);
    g_prefs.putUShort("wifiInt", g_settings.wifiScanIntervalMs);
    g_prefs.putUShort("bleInt", g_settings.bleScanIntervalMs);
    g_prefs.putBool("monEn", g_settings.monitoringEnabled);
    g_prefs.putBool("alWifi", g_settings.alertOnNewWifi);
    g_prefs.putBool("alBle", g_settings.alertOnNewBle);
    g_prefs.putBool("alDeauth", g_settings.alertOnDeauth);
    g_prefs.putBool("alGone", g_settings.alertOnDeviceGone);
}

void factoryReset() {
    g_prefs.clear();
    g_prefs.end();
    Preferences sigPrefs;
    sigPrefs.begin("spectr_sig", false);
    sigPrefs.clear();
    sigPrefs.end();
    delay(200);
    ESP.restart();
}

bool loadCustomSignatures(CustomSignature* out, size_t max) {
    Preferences p;
    p.begin("spectr_sig", true);
    size_t len = p.getBytesLength("sigs");
    if (len == 0 || len > sizeof(CustomSignature) * max) { p.end(); return false; }
    p.getBytes("sigs", out, len);
    p.end();
    return true;
}

bool saveCustomSignatures(const CustomSignature* in, size_t max) {
    Preferences p;
    p.begin("spectr_sig", false);
    bool ok = p.putBytes("sigs", in, sizeof(CustomSignature) * max) > 0;
    p.end();
    return ok;
}

String exportConfigJson() {
    JsonDocument doc;
    doc["version"] = FW_VERSION;
    JsonObject s = doc["settings"].to<JsonObject>();
    s["apSsid"] = g_settings.apSsid;
    s["apChannel"] = g_settings.apChannel;
    s["apHidden"] = g_settings.apHidden;
    s["wifiScanIntervalMs"] = g_settings.wifiScanIntervalMs;
    s["bleScanIntervalMs"] = g_settings.bleScanIntervalMs;
    s["monitoringEnabled"] = g_settings.monitoringEnabled;
    s["alertOnNewWifi"] = g_settings.alertOnNewWifi;
    s["alertOnNewBle"] = g_settings.alertOnNewBle;
    s["alertOnDeauth"] = g_settings.alertOnDeauth;
    s["alertOnDeviceGone"] = g_settings.alertOnDeviceGone;
    // Passwords deliberately excluded from export for safety.

    JsonArray sigs = doc["customSignatures"].to<JsonArray>();
    CustomSignature tmp[MAX_CUSTOM_SIGNATURES];
    size_t n = device_intel::listCustomSignatures(tmp, MAX_CUSTOM_SIGNATURES);
    for (size_t i = 0; i < n; i++) {
        JsonObject o = sigs.add<JsonObject>();
        o["label"] = tmp[i].label;
        o["matchSubstr"] = tmp[i].matchSubstr;
        o["hasOui"] = tmp[i].hasOui;
        o["radio"] = tmp[i].radio == RadioType::RADIO_WIFI ? "wifi" : "ble";
        char ouiStr[10];
        snprintf(ouiStr, sizeof(ouiStr), "%02X:%02X:%02X", tmp[i].matchOui[0], tmp[i].matchOui[1], tmp[i].matchOui[2]);
        o["oui"] = ouiStr;
    }

    String out;
    serializeJson(doc, out);
    return out;
}

bool importConfigJson(const String& json) {
    JsonDocument doc;
    if (deserializeJson(doc, json) != DeserializationError::Ok) return false;
    JsonObject s = doc["settings"];
    if (!s.isNull()) {
        strncpy(g_settings.apSsid, s["apSsid"] | "", sizeof(g_settings.apSsid) - 1);
        g_settings.apChannel = s["apChannel"] | g_settings.apChannel;
        g_settings.apHidden = s["apHidden"] | g_settings.apHidden;
        g_settings.wifiScanIntervalMs = s["wifiScanIntervalMs"] | g_settings.wifiScanIntervalMs;
        g_settings.bleScanIntervalMs = s["bleScanIntervalMs"] | g_settings.bleScanIntervalMs;
        g_settings.monitoringEnabled = s["monitoringEnabled"] | g_settings.monitoringEnabled;
        g_settings.alertOnNewWifi = s["alertOnNewWifi"] | g_settings.alertOnNewWifi;
        g_settings.alertOnNewBle = s["alertOnNewBle"] | g_settings.alertOnNewBle;
        g_settings.alertOnDeauth = s["alertOnDeauth"] | g_settings.alertOnDeauth;
        g_settings.alertOnDeviceGone = s["alertOnDeviceGone"] | g_settings.alertOnDeviceGone;
        save();
    }
    JsonArray sigs = doc["customSignatures"];
    if (!sigs.isNull()) {
        for (JsonObject o : sigs) {
            CustomSignature cs;
            strncpy(cs.label, o["label"] | "", sizeof(cs.label) - 1);
            strncpy(cs.matchSubstr, o["matchSubstr"] | "", sizeof(cs.matchSubstr) - 1);
            cs.hasOui = o["hasOui"] | false;
            cs.radio = (strcmp(o["radio"] | "ble", "wifi") == 0) ? RadioType::RADIO_WIFI : RadioType::RADIO_BLE;
            String oui = o["oui"] | "";
            unsigned int b0, b1, b2;
            if (sscanf(oui.c_str(), "%02x:%02x:%02x", &b0, &b1, &b2) == 3) {
                cs.matchOui[0] = b0; cs.matchOui[1] = b1; cs.matchOui[2] = b2;
            }
            device_intel::addCustomSignature(cs);
        }
    }
    return true;
}

} // namespace storage
