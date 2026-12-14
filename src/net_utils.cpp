#include "net_utils.h"
#include "storage.h"
#include "oui_database.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ESP32Ping.h>
#include <esp_wifi.h>

namespace net_utils {

void begin() {}

bool uplinkConnect() {
    auto& s = storage::settings();
    if (!s.uplinkSsid[0]) return false;
    WiFi.begin(s.uplinkSsid, s.uplinkPassword);
    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 8000) {
        delay(100);
    }
    return WiFi.status() == WL_CONNECTED;
}

bool uplinkConnected() { return WiFi.status() == WL_CONNECTED; }

void uplinkDisconnect() { WiFi.disconnect(false); }

String uplinkStatusJson() {
    bool up = uplinkConnected();
    String out = "{\"connected\":" + String(up ? "true" : "false");
    if (up) {
        out += ",\"ip\":\"" + WiFi.localIP().toString() + "\"";
        out += ",\"rssi\":" + String(WiFi.RSSI());
        out += ",\"ssid\":\"" + WiFi.SSID() + "\"";
    } else {
        out += ",\"note\":\"Not connected. The ESP32-C3 has a single radio: configure an uplink network "
               "in Settings to enable DNS/ping/HTTP tools. Scanning will briefly interrupt this link while active.\"";
    }
    out += "}";
    return out;
}

String gatewayInfoJson() {
    String out = "{";
    out += "\"apIp\":\"" + WiFi.softAPIP().toString() + "\"";
    out += ",\"apSubnet\":\"255.255.255.0\"";
    out += ",\"apMac\":\"" + WiFi.softAPmacAddress() + "\"";
    out += ",\"stationCount\":" + String(WiFi.softAPgetStationNum());
    out += ",\"dhcpServer\":true";
    out += ",\"dhcpRangeStart\":\"192.168.4.2\"";
    out += ",\"dhcpRangeEnd\":\"192.168.4.20\"";
    out += "}";
    return out;
}

String dhcpClientsJson() {
    wifi_sta_list_t staList;
    if (esp_wifi_ap_get_sta_list(&staList) != ESP_OK) return "[]";
    String out = "[";
    for (int i = 0; i < staList.num; i++) {
        if (i) out += ",";
        auto& sta = staList.sta[i];
        char mac[18];
        snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
                 sta.mac[0], sta.mac[1], sta.mac[2], sta.mac[3], sta.mac[4], sta.mac[5]);
        out += "{\"mac\":\"" + String(mac) + "\",\"rssi\":" + String(sta.rssi) + "}";
    }
    out += "]";
    return out;
}

String dnsLookupJson(const String& hostname) {
    if (!uplinkConnected()) {
        return "{\"ok\":false,\"error\":\"No internet uplink configured/connected (Settings > Uplink Wi-Fi).\"}";
    }
    IPAddress ip;
    bool ok = WiFi.hostByName(hostname.c_str(), ip);
    String out = "{\"ok\":" + String(ok ? "true" : "false");
    if (ok) out += ",\"ip\":\"" + ip.toString() + "\"";
    else out += ",\"error\":\"Resolution failed\"";
    out += "}";
    return out;
}

String pingJson(const String& host, uint8_t count) {
    if (!uplinkConnected()) {
        return "{\"ok\":false,\"error\":\"No internet uplink configured/connected (Settings > Uplink Wi-Fi).\"}";
    }
    if (count == 0) count = 4;
    if (count > 10) count = 10;
    bool ok = Ping.ping(host.c_str(), count);
    String out = "{\"ok\":" + String(ok ? "true" : "false");
    if (ok) {
        // ESP32Ping only exposes the average round-trip time, not per-packet
        // min/max — a library limitation, not something SPECTR is hiding.
        out += ",\"avgMs\":" + String(Ping.averageTime());
    } else {
        out += ",\"error\":\"Host unreachable or ICMP blocked\"";
    }
    out += "}";
    return out;
}

String httpHeadersJson(const String& url) {
    if (!uplinkConnected()) {
        return "{\"ok\":false,\"error\":\"No internet uplink configured/connected (Settings > Uplink Wi-Fi).\"}";
    }
    HTTPClient http;
    if (!http.begin(url)) {
        return "{\"ok\":false,\"error\":\"Invalid URL\"}";
    }
    // HTTPClient requires naming headers to collect up front (no "collect
    // all" wildcard in this library) — this covers the common/diagnostically
    // useful response headers.
    static const char* kHeaders[] = {
        "Content-Type", "Content-Length", "Server", "Date", "Last-Modified",
        "ETag", "Cache-Control", "Set-Cookie", "Location", "X-Powered-By",
        "Strict-Transport-Security", "Content-Security-Policy",
        "Access-Control-Allow-Origin", "Vary", "Connection",
    };
    http.collectHeaders(kHeaders, sizeof(kHeaders) / sizeof(kHeaders[0]));
    int code = http.sendRequest("HEAD");
    String out = "{\"ok\":true,\"status\":" + String(code) + ",\"headers\":[";
    bool first = true;
    for (int i = 0; i < http.headers(); i++) {
        if (!first) out += ",";
        first = false;
        out += "{\"name\":\"" + http.headerName(i) + "\",\"value\":\"" + http.header(i) + "\"}";
    }
    out += "]}";
    http.end();
    return out;
}

// Common ports people look up while triaging a network. Not exhaustive —
// the WebUI links to IANA's registry for anything not listed.
String portReferenceJson() {
    static const char* table[][3] = {
        {"20", "tcp", "FTP (data)"}, {"21", "tcp", "FTP (control)"},
        {"22", "tcp", "SSH"}, {"23", "tcp", "Telnet"},
        {"25", "tcp", "SMTP"}, {"53", "udp/tcp", "DNS"},
        {"67", "udp", "DHCP (server)"}, {"68", "udp", "DHCP (client)"},
        {"80", "tcp", "HTTP"}, {"110", "tcp", "POP3"},
        {"123", "udp", "NTP"}, {"143", "tcp", "IMAP"},
        {"161", "udp", "SNMP"}, {"389", "tcp", "LDAP"},
        {"443", "tcp", "HTTPS"}, {"445", "tcp", "SMB"},
        {"514", "udp", "Syslog"}, {"587", "tcp", "SMTP (submission)"},
        {"631", "tcp", "IPP (printing)"}, {"853", "tcp", "DNS over TLS"},
        {"993", "tcp", "IMAPS"}, {"995", "tcp", "POP3S"},
        {"1883", "tcp", "MQTT"}, {"1900", "udp", "SSDP/UPnP"},
        {"3306", "tcp", "MySQL"}, {"3389", "tcp", "RDP"},
        {"5353", "udp", "mDNS"}, {"5900", "tcp", "VNC"},
        {"8080", "tcp", "HTTP (alt)"}, {"8883", "tcp", "MQTT over TLS"},
    };
    String out = "[";
    for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); i++) {
        if (i) out += ",";
        out += "{\"port\":" + String(table[i][0]) + ",\"proto\":\"" + table[i][1] + "\",\"service\":\"" + table[i][2] + "\"}";
    }
    out += "]";
    return out;
}

String ouiLookupJson(const String& macOrPrefix) {
    unsigned int b0, b1, b2;
    if (sscanf(macOrPrefix.c_str(), "%02x:%02x:%02x", &b0, &b1, &b2) != 3 &&
        sscanf(macOrPrefix.c_str(), "%02x-%02x-%02x", &b0, &b1, &b2) != 3 &&
        sscanf(macOrPrefix.c_str(), "%02x%02x%02x", &b0, &b1, &b2) != 3) {
        return "{\"ok\":false,\"error\":\"Enter at least the first 3 octets, e.g. AA:BB:CC\"}";
    }
    uint8_t mac[6] = { (uint8_t)b0, (uint8_t)b1, (uint8_t)b2, 0, 0, 0 };
    const char* vendor = oui_lookup(mac);
    String out = "{\"ok\":true,\"randomized\":" + String(oui_is_randomized(mac) ? "true" : "false");
    out += ",\"vendor\":\"" + String(vendor ? vendor : "") + "\"}";
    return out;
}

} // namespace net_utils
