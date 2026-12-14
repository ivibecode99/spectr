#pragma once
#include <Arduino.h>

// Network Utilities tab. Pure-math tools (IPv4/CIDR/subnet calculators,
// Base64/URL/Hex encode-decode, JSON formatter, QR code generation, hash
// calculator) run entirely client-side in the browser (see data/js/utils.js)
// — they need no device state and running them on the ESP32-C3 would only
// add a network round-trip for no benefit. This module covers the utilities
// that genuinely need the device's own radio/network stack.
namespace net_utils {

void begin();

// Optional uplink Wi-Fi join (STA), used only by the internet-dependent
// tools below. When not configured/connected, those tools report the
// limitation instead of failing silently.
bool uplinkConnect();
bool uplinkConnected();
void uplinkDisconnect();
String uplinkStatusJson();

String gatewayInfoJson();      // AP-side gateway/subnet/DHCP server info
String dhcpClientsJson();      // stations currently associated to SPECTR's AP
String dnsLookupJson(const String& hostname);
String pingJson(const String& host, uint8_t count);
String httpHeadersJson(const String& url); // GET headers from a user-specified, authorized endpoint
String portReferenceJson();    // static well-known-ports table
String ouiLookupJson(const String& macOrPrefix); // vendor lookup for the Utilities tab

} // namespace net_utils
