#pragma once
#include <Arduino.h>

// Lightweight, bundled OUI (first 3 MAC octets) -> vendor lookup.
// This is NOT the full IEEE registry (that's tens of thousands of entries
// and would not fit comfortably in flash alongside everything else SPECTR
// does) — it's a curated ~220-entry table biased toward vendors relevant to
// wireless security work: common router/AP makers, phone/laptop vendors,
// IoT/smart-home brands, and the specific device classes SPECTR's Device
// Intelligence engine looks for (Espressif, Apple, Samsung, Tile, etc).
// Unknown prefixes return nullptr — callers must treat that as "no match",
// never as "no vendor".
const char* oui_lookup(const uint8_t mac[6]);

// True if the MAC's locally-administered bit is set (bit 1 of first octet),
// i.e. a randomized/private address rather than a factory-assigned one.
// Used to flag BLE addresses that can't be OUI-matched at all.
bool oui_is_randomized(const uint8_t mac[6]);
