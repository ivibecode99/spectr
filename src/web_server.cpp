#include "web_server.h"
#include <ESPAsyncWebServer.h>
#include <AsyncJson.h>
#include <LittleFS.h>
#include <Update.h>
#include <WiFi.h>
#include "wifi_scanner.h"
#include "ble_scanner.h"
#include "device_intel.h"
#include "event_manager.h"
#include "net_utils.h"
#include "system_manager.h"
#include "storage.h"
#include "spectr_config.h"

namespace web_server {

static AsyncWebServer g_server(SPECTR_HTTP_PORT);
static AsyncWebSocket g_ws(SPECTR_WS_PATH);

// ---------------- helpers ----------------
static bool authOk(AsyncWebServerRequest* req) {
    auto& pass = storage::settings().webUiPassword;
    if (!pass[0]) return true; // no password configured => open (first-run default)
    if (req->authenticate("admin", pass)) return true;
    req->requestAuthentication("SPECTR");
    return false;
}

static void sendJson(AsyncWebServerRequest* req, const String& json, int code = 200) {
    auto* res = req->beginResponse(code, "application/json", json);
    res->addHeader("Cache-Control", "no-store");
    req->send(res);
}

static bool parseMac(const String& s, uint8_t out[6]) {
    unsigned int b[6];
    if (sscanf(s.c_str(), "%02x:%02x:%02x:%02x:%02x:%02x", &b[0],&b[1],&b[2],&b[3],&b[4],&b[5]) != 6) return false;
    for (int i = 0; i < 6; i++) out[i] = (uint8_t)b[i];
    return true;
}

// ---------------- route registration ----------------
static void registerDashboardRoutes() {
    g_server.on("/api/system", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        sendJson(req, system_manager::systemInfoJson());
    });

    g_server.on("/api/dashboard", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        uint16_t perChannel[14];
        wifi_scanner::channelCongestion(perChannel);
        String congestion = "[";
        for (int i = 1; i <= 13; i++) {
            if (i > 1) congestion += ",";
            congestion += String(perChannel[i]);
        }
        congestion += "]";

        String out = "{";
        out += "\"wifiApCount\":" + String(wifi_scanner::apCount());
        out += ",\"bleDeviceCount\":" + String(ble_scanner::deviceCount());
        out += ",\"hiddenApCount\":" + String(wifi_scanner::hiddenApCount());
        out += ",\"evilTwinSuspectCount\":" + String(wifi_scanner::evilTwinSuspectCount());
        out += ",\"trackerSuspectCount\":" + String(ble_scanner::trackerSuspectCount());
        out += ",\"eventCount\":" + String(g_events.count());
        out += ",\"totalEventsLogged\":" + String(g_events.totalEverLogged());
        out += ",\"monitoringEnabled\":" + String(storage::settings().monitoringEnabled ? "true" : "false");
        out += ",\"channelCongestion\":" + congestion;
        out += ",\"freeHeap\":" + String(ESP.getFreeHeap());
        out += ",\"uptimeMs\":" + String(millis());
        out += "}";
        sendJson(req, out);
    });

    g_server.on("/api/system/reboot", HTTP_POST, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        sendJson(req, "{\"ok\":true}");
        system_manager::reboot();
    });

    g_server.on("/api/system/factory-reset", HTTP_POST, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        sendJson(req, "{\"ok\":true}");
        system_manager::factoryReset();
    });
}

static void registerWifiRoutes() {
    g_server.on("/api/wifi/aps", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        sendJson(req, wifi_scanner::apsToJson());
    });

    AsyncCallbackJsonWebHandler* fav = new AsyncCallbackJsonWebHandler("/api/wifi/aps/favorite",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            if (!authOk(req)) return;
            uint8_t mac[6];
            if (!parseMac(json["bssid"] | "", mac)) { sendJson(req, "{\"ok\":false}", 400); return; }
            bool ok = wifi_scanner::setFavorite(mac, json["fav"] | true);
            sendJson(req, String("{\"ok\":") + (ok ? "true" : "false") + "}");
        });
    g_server.addHandler(fav);

    AsyncCallbackJsonWebHandler* ign = new AsyncCallbackJsonWebHandler("/api/wifi/aps/ignore",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            if (!authOk(req)) return;
            uint8_t mac[6];
            if (!parseMac(json["bssid"] | "", mac)) { sendJson(req, "{\"ok\":false}", 400); return; }
            bool ok = wifi_scanner::setIgnored(mac, json["ignored"] | true);
            sendJson(req, String("{\"ok\":") + (ok ? "true" : "false") + "}");
        });
    g_server.addHandler(ign);

    AsyncCallbackJsonWebHandler* note = new AsyncCallbackJsonWebHandler("/api/wifi/aps/note",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            if (!authOk(req)) return;
            uint8_t mac[6];
            if (!parseMac(json["bssid"] | "", mac)) { sendJson(req, "{\"ok\":false}", 400); return; }
            bool ok = wifi_scanner::setNote(mac, json["note"] | "");
            sendJson(req, String("{\"ok\":") + (ok ? "true" : "false") + "}");
        });
    g_server.addHandler(note);

    g_server.on("/api/wifi/clear", HTTP_POST, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        wifi_scanner::clearAll();
        sendJson(req, "{\"ok\":true}");
    });
}

static void registerBleRoutes() {
    g_server.on("/api/ble/devices", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        sendJson(req, ble_scanner::devicesToJson());
    });

    AsyncCallbackJsonWebHandler* fav = new AsyncCallbackJsonWebHandler("/api/ble/devices/favorite",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            if (!authOk(req)) return;
            uint8_t mac[6];
            if (!parseMac(json["addr"] | "", mac)) { sendJson(req, "{\"ok\":false}", 400); return; }
            bool ok = ble_scanner::setFavorite(mac, json["fav"] | true);
            sendJson(req, String("{\"ok\":") + (ok ? "true" : "false") + "}");
        });
    g_server.addHandler(fav);

    AsyncCallbackJsonWebHandler* ign = new AsyncCallbackJsonWebHandler("/api/ble/devices/ignore",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            if (!authOk(req)) return;
            uint8_t mac[6];
            if (!parseMac(json["addr"] | "", mac)) { sendJson(req, "{\"ok\":false}", 400); return; }
            bool ok = ble_scanner::setIgnored(mac, json["ignored"] | true);
            sendJson(req, String("{\"ok\":") + (ok ? "true" : "false") + "}");
        });
    g_server.addHandler(ign);

    AsyncCallbackJsonWebHandler* note = new AsyncCallbackJsonWebHandler("/api/ble/devices/note",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            if (!authOk(req)) return;
            uint8_t mac[6];
            if (!parseMac(json["addr"] | "", mac)) { sendJson(req, "{\"ok\":false}", 400); return; }
            bool ok = ble_scanner::setNote(mac, json["note"] | "");
            sendJson(req, String("{\"ok\":") + (ok ? "true" : "false") + "}");
        });
    g_server.addHandler(note);

    g_server.on("/api/ble/clear", HTTP_POST, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        ble_scanner::clearAll();
        sendJson(req, "{\"ok\":true}");
    });
}

static void registerSignatureRoutes() {
    g_server.on("/api/signatures", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        sendJson(req, device_intel::customSignaturesToJson());
    });

    AsyncCallbackJsonWebHandler* add = new AsyncCallbackJsonWebHandler("/api/signatures",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            if (!authOk(req)) return;
            CustomSignature cs;
            strncpy(cs.label, json["label"] | "", sizeof(cs.label) - 1);
            strncpy(cs.matchSubstr, json["matchSubstr"] | "", sizeof(cs.matchSubstr) - 1);
            cs.radio = (String(json["radio"] | "ble") == "wifi") ? RadioType::RADIO_WIFI : RadioType::RADIO_BLE;
            String oui = json["oui"] | "";
            if (oui.length()) {
                unsigned int b0, b1, b2;
                if (sscanf(oui.c_str(), "%02x:%02x:%02x", &b0, &b1, &b2) == 3) {
                    cs.hasOui = true;
                    cs.matchOui[0] = b0; cs.matchOui[1] = b1; cs.matchOui[2] = b2;
                }
            }
            bool ok = device_intel::addCustomSignature(cs);
            sendJson(req, String("{\"ok\":") + (ok ? "true" : "false") + "}");
        });
    g_server.addHandler(add);

    // Plain query-param form rather than a /signatures/:index regex route —
    // avoids pulling in ASYNCWEBSERVER_REGEX (std::regex) just for one
    // endpoint's path parameter.
    g_server.on("/api/signatures", HTTP_DELETE, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        if (!req->hasParam("index")) { sendJson(req, "{\"ok\":false}", 400); return; }
        int idx = req->getParam("index")->value().toInt();
        bool ok = device_intel::removeCustomSignature(idx);
        sendJson(req, String("{\"ok\":") + (ok ? "true" : "false") + "}");
    });
}

static void registerEventRoutes() {
    g_server.on("/api/events", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        size_t max = req->hasParam("max") ? req->getParam("max")->value().toInt() : 50;
        sendJson(req, g_events.toJson(max));
    });

    g_server.on("/api/events/export.csv", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        auto* res = req->beginResponse(200, "text/csv", g_events.toCsv());
        res->addHeader("Content-Disposition", "attachment; filename=spectr-events.csv");
        req->send(res);
    });

    g_server.on("/api/events/export.json", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        auto* res = req->beginResponse(200, "application/json", g_events.toJson(MAX_EVENTS));
        res->addHeader("Content-Disposition", "attachment; filename=spectr-events.json");
        req->send(res);
    });

    g_server.on("/api/events", HTTP_DELETE, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        g_events.clear();
        sendJson(req, "{\"ok\":true}");
    });
}

static void registerNetRoutes() {
    g_server.on("/api/net/gateway", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        sendJson(req, net_utils::gatewayInfoJson());
    });
    g_server.on("/api/net/dhcp-clients", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        sendJson(req, net_utils::dhcpClientsJson());
    });
    g_server.on("/api/net/ports", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        sendJson(req, net_utils::portReferenceJson());
    });
    g_server.on("/api/net/uplink/status", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        sendJson(req, net_utils::uplinkStatusJson());
    });
    g_server.on("/api/net/uplink/connect", HTTP_POST, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        bool ok = net_utils::uplinkConnect();
        sendJson(req, String("{\"ok\":") + (ok ? "true" : "false") + "}");
    });
    g_server.on("/api/net/dns", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        if (!req->hasParam("host")) { sendJson(req, "{\"ok\":false}", 400); return; }
        sendJson(req, net_utils::dnsLookupJson(req->getParam("host")->value()));
    });
    g_server.on("/api/net/ping", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        if (!req->hasParam("host")) { sendJson(req, "{\"ok\":false}", 400); return; }
        uint8_t count = req->hasParam("count") ? req->getParam("count")->value().toInt() : 4;
        sendJson(req, net_utils::pingJson(req->getParam("host")->value(), count));
    });
    g_server.on("/api/net/http-headers", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        if (!req->hasParam("url")) { sendJson(req, "{\"ok\":false}", 400); return; }
        sendJson(req, net_utils::httpHeadersJson(req->getParam("url")->value()));
    });
    g_server.on("/api/net/oui", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        if (!req->hasParam("mac")) { sendJson(req, "{\"ok\":false}", 400); return; }
        sendJson(req, net_utils::ouiLookupJson(req->getParam("mac")->value()));
    });
}

static void registerSettingsRoutes() {
    g_server.on("/api/settings", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        auto& s = storage::settings();
        String out = "{";
        out += "\"apSsid\":\"" + String(s.apSsid) + "\"";
        out += ",\"apChannel\":" + String(s.apChannel);
        out += ",\"apHidden\":" + String(s.apHidden ? "true" : "false");
        out += ",\"uplinkSsid\":\"" + String(s.uplinkSsid) + "\"";
        out += ",\"wifiScanIntervalMs\":" + String(s.wifiScanIntervalMs);
        out += ",\"bleScanIntervalMs\":" + String(s.bleScanIntervalMs);
        out += ",\"monitoringEnabled\":" + String(s.monitoringEnabled ? "true" : "false");
        out += ",\"alertOnNewWifi\":" + String(s.alertOnNewWifi ? "true" : "false");
        out += ",\"alertOnNewBle\":" + String(s.alertOnNewBle ? "true" : "false");
        out += ",\"alertOnDeauth\":" + String(s.alertOnDeauth ? "true" : "false");
        out += ",\"alertOnDeviceGone\":" + String(s.alertOnDeviceGone ? "true" : "false");
        out += ",\"hasWebUiPassword\":" + String(s.webUiPassword[0] ? "true" : "false");
        out += "}";
        sendJson(req, out);
    });

    AsyncCallbackJsonWebHandler* set = new AsyncCallbackJsonWebHandler("/api/settings",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            if (!authOk(req)) return;
            auto& s = storage::settings();
            if (json["apSsid"].is<const char*>()) strncpy(s.apSsid, json["apSsid"], sizeof(s.apSsid) - 1);
            if (json["apPassword"].is<const char*>()) strncpy(s.apPassword, json["apPassword"], sizeof(s.apPassword) - 1);
            if (json["webUiPassword"].is<const char*>()) strncpy(s.webUiPassword, json["webUiPassword"], sizeof(s.webUiPassword) - 1);
            if (json["uplinkSsid"].is<const char*>()) strncpy(s.uplinkSsid, json["uplinkSsid"], sizeof(s.uplinkSsid) - 1);
            if (json["uplinkPassword"].is<const char*>()) strncpy(s.uplinkPassword, json["uplinkPassword"], sizeof(s.uplinkPassword) - 1);
            if (json["apChannel"].is<int>()) s.apChannel = json["apChannel"];
            if (json["apHidden"].is<bool>()) s.apHidden = json["apHidden"];
            if (json["wifiScanIntervalMs"].is<int>()) s.wifiScanIntervalMs = json["wifiScanIntervalMs"];
            if (json["bleScanIntervalMs"].is<int>()) s.bleScanIntervalMs = json["bleScanIntervalMs"];
            if (json["monitoringEnabled"].is<bool>()) s.monitoringEnabled = json["monitoringEnabled"];
            if (json["alertOnNewWifi"].is<bool>()) s.alertOnNewWifi = json["alertOnNewWifi"];
            if (json["alertOnNewBle"].is<bool>()) s.alertOnNewBle = json["alertOnNewBle"];
            if (json["alertOnDeauth"].is<bool>()) s.alertOnDeauth = json["alertOnDeauth"];
            if (json["alertOnDeviceGone"].is<bool>()) s.alertOnDeviceGone = json["alertOnDeviceGone"];
            storage::save();
            sendJson(req, "{\"ok\":true}");
        });
    g_server.addHandler(set);

    g_server.on("/api/config/export", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!authOk(req)) return;
        auto* res = req->beginResponse(200, "application/json", storage::exportConfigJson());
        res->addHeader("Content-Disposition", "attachment; filename=spectr-config.json");
        req->send(res);
    });

    AsyncCallbackJsonWebHandler* imp = new AsyncCallbackJsonWebHandler("/api/config/import",
        [](AsyncWebServerRequest* req, JsonVariant& json) {
            if (!authOk(req)) return;
            String raw;
            serializeJson(json, raw);
            bool ok = storage::importConfigJson(raw);
            sendJson(req, String("{\"ok\":") + (ok ? "true" : "false") + "}");
        });
    g_server.addHandler(imp);
}

static void registerOtaRoute() {
    g_server.on("/api/ota", HTTP_POST,
        [](AsyncWebServerRequest* req) {
            bool ok = !Update.hasError();
            String msg = ok ? "{\"ok\":true}" : ("{\"ok\":false,\"error\":\"" + system_manager::otaError() + "\"}");
            AsyncWebServerResponse* res = req->beginResponse(ok ? 200 : 500, "application/json", msg);
            res->addHeader("Connection", "close");
            req->send(res);
            if (ok) { delay(500); ESP.restart(); }
        },
        [](AsyncWebServerRequest* req, String filename, size_t index, uint8_t* data, size_t len, bool final) {
            if (!authOk(req)) return;
            if (index == 0) {
                size_t total = req->contentLength();
                system_manager::otaBegin(total ? total : UPDATE_SIZE_UNKNOWN);
            }
            system_manager::otaWrite(data, len);
            if (final) system_manager::otaEnd();
        });
}

static void onWsEvent(AsyncWebSocket* server, AsyncWebSocketClient* client,
                       AwsEventType type, void* arg, uint8_t* data, size_t len) {
    // Clients only receive pushes (dashboard counters, new events); SPECTR
    // doesn't accept commands over the socket, so inbound frames are ignored.
}

void begin() {
    if (!LittleFS.begin(true)) {
        // Filesystem partition missing/corrupt — the WebUI can't be served.
        // Still bring up the API so Settings/System tabs and OTA work,
        // letting the operator recover by re-flashing.
    }

    registerDashboardRoutes();
    registerWifiRoutes();
    registerBleRoutes();
    registerSignatureRoutes();
    registerEventRoutes();
    registerNetRoutes();
    registerSettingsRoutes();
    registerOtaRoute();

    g_ws.onEvent(onWsEvent);
    g_server.addHandler(&g_ws);

    g_server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html").setCacheControl("max-age=3600");
    g_server.onNotFound([](AsyncWebServerRequest* req) {
        if (req->method() == HTTP_OPTIONS) { req->send(200); return; }
        // SPA fallback so client-side routes (e.g. /#/wifi) still load index.html.
        req->send(LittleFS, "/index.html", "text/html");
    });

    g_server.begin();
}

void loop() {
    g_ws.cleanupClients();
}

void broadcastDashboard() {
    if (g_ws.count() == 0) return;
    uint16_t perChannel[14];
    wifi_scanner::channelCongestion(perChannel);
    String out = "{\"type\":\"dashboard\",\"wifiApCount\":" + String(wifi_scanner::apCount());
    out += ",\"bleDeviceCount\":" + String(ble_scanner::deviceCount());
    out += ",\"eventCount\":" + String(g_events.count());
    out += ",\"freeHeap\":" + String(ESP.getFreeHeap());
    out += "}";
    g_ws.textAll(out);
}

void broadcastEvent(const String& eventJson) {
    if (g_ws.count() == 0) return;
    g_ws.textAll("{\"type\":\"event\",\"event\":" + eventJson + "}");
}

} // namespace web_server
