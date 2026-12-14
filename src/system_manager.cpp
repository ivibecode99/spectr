#include "system_manager.h"
#include "storage.h"
#include "spectr_config.h"
#include <Update.h>
#include <esp_chip_info.h>
#include <esp_flash.h>
#include <WiFi.h>

namespace system_manager {

static String g_otaError;

void begin() {}

String systemInfoJson() {
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    uint32_t flashSize = 0;
    esp_flash_get_size(nullptr, &flashSize);

    String out = "{";
    out += "\"firmware\":\"SPECTR\"";
    out += ",\"version\":\"" + String(FW_VERSION) + "\"";
    out += ",\"chipModel\":\"ESP32-C3\"";
    out += ",\"chipRevision\":" + String(chip.revision);
    out += ",\"chipCores\":" + String(chip.cores);
    out += ",\"cpuFreqMHz\":" + String(getCpuFrequencyMhz());
    out += ",\"flashSizeBytes\":" + String(flashSize);
    out += ",\"sketchSizeBytes\":" + String(ESP.getSketchSize());
    out += ",\"freeSketchSpaceBytes\":" + String(ESP.getFreeSketchSpace());
    out += ",\"freeHeapBytes\":" + String(ESP.getFreeHeap());
    out += ",\"minFreeHeapBytes\":" + String(ESP.getMinFreeHeap());
    out += ",\"uptimeMs\":" + String(millis());
    out += ",\"macAp\":\"" + WiFi.softAPmacAddress() + "\"";
    out += ",\"sdkVersion\":\"" + String(ESP.getSdkVersion()) + "\"";
    out += "}";
    return out;
}

void reboot() {
    delay(200);
    ESP.restart();
}

void factoryReset() {
    storage::factoryReset(); // restarts internally
}

bool otaBegin(size_t totalSize) {
    g_otaError = "";
    if (!Update.begin(totalSize)) {
        g_otaError = Update.errorString();
        return false;
    }
    return true;
}

bool otaWrite(uint8_t* data, size_t len) {
    if (Update.write(data, len) != len) {
        g_otaError = Update.errorString();
        return false;
    }
    return true;
}

bool otaEnd() {
    if (!Update.end(true)) {
        g_otaError = Update.errorString();
        return false;
    }
    return true;
}

String otaError() { return g_otaError; }

} // namespace system_manager
