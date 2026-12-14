#pragma once
#include <Arduino.h>
#include "device_record.h"

// Wi-Fi toolkit: periodic active scanning for AP enumeration (SSID, BSSID,
// channel, RSSI, encryption, hidden-SSID) plus a promiscuous management-
// frame sniff window for things a plain scan can't see (deauth/disassoc
// activity, probe requests, beacon rate). The two modes are time-sliced by
// the scheduler in main.cpp since the ESP32-C3 has a single 2.4GHz radio.
namespace wifi_scanner {

void begin();

// Called by the scheduler. Non-blocking: kicks off / polls the async scan.
void startScan();
bool scanInProgress();
void pollScan();   // call frequently; harvests results when scan completes

// Promiscuous sniff window for management frames (deauth/disassoc/probe).
void startSniffWindow();
void stopSniffWindow();
bool sniffActive();

// Data access for the web API / JSON serializer.
size_t apCount();
bool getAp(size_t index, WifiApRecord& out);
bool findApByBssid(const uint8_t bssid[6], WifiApRecord& out);
String apsToJson();
String apToJson(const WifiApRecord& ap);

// Dashboard aggregates.
void channelCongestion(uint16_t outPerChannel[14]); // index 1..13 used
uint16_t hiddenApCount();
uint16_t evilTwinSuspectCount();

// User actions from the WebUI.
bool setFavorite(const uint8_t bssid[6], bool fav);
bool setIgnored(const uint8_t bssid[6], bool ignored);
bool setNote(const uint8_t bssid[6], const char* note);
void clearAll();

// Housekeeping: ages out stale entries, re-evaluates deauth burst windows.
void housekeeping();

} // namespace wifi_scanner
