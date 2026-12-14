#pragma once
#include <Arduino.h>

// System tab: chip/hardware info, resource counters, and device lifecycle
// actions (reboot, factory reset, OTA update).
namespace system_manager {

void begin();
String systemInfoJson();     // version, chip model/revision, flash size, uptime, heap
void reboot();
void factoryReset();         // delegates to storage::factoryReset()

// OTA update: accepts a firmware.bin uploaded via the WebUI (multipart) and
// flashes it using the Arduino Update library (standard A/B OTA partitions,
// see partitions.csv). This is the in-field update path; first installation
// still goes through the ESP Web Tools browser installer (section 14 of the
// spec), since OTA needs a working firmware already on the device.
bool otaBegin(size_t totalSize);
bool otaWrite(uint8_t* data, size_t len);
bool otaEnd();
String otaError();

} // namespace system_manager
