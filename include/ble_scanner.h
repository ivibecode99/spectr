#pragma once
#include <Arduino.h>
#include "device_record.h"

// Bluetooth LE toolkit: active scanning, advertisement parsing (name,
// manufacturer data, service UUIDs), and — only where NimBLE's security
// manager already completed a legitimate pairing initiated by the user —
// authorized GATT inspection. SPECTR never initiates unsolicited connections
// to third-party devices to probe them; that would cross from passive
// observation into active interrogation of hardware the operator doesn't
// own, which is out of scope for a defensive tool.
namespace ble_scanner {

void begin();
void startScanWindow();
void stopScanWindow();
bool scanActive();

size_t deviceCount();
bool getDevice(size_t index, BleDeviceRecord& out);
bool findDeviceByAddr(const uint8_t addr[6], BleDeviceRecord& out);
String devicesToJson();
String deviceToJson(const BleDeviceRecord& d);

uint16_t trackerSuspectCount(); // AirTag/Tile/SmartTag classes currently tracked

bool setFavorite(const uint8_t addr[6], bool fav);
bool setIgnored(const uint8_t addr[6], bool ignored);
bool setNote(const uint8_t addr[6], const char* note);
void clearAll();

void housekeeping();

} // namespace ble_scanner
