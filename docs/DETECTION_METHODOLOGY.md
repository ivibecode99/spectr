# SPECTR — Detection Methodology

Every classification SPECTR produces is a heuristic with a stated confidence
tier. This document says what each one is actually based on, and its known
false-positive modes, so the Intelligence tab's labels aren't a black box.

| Class | Signal | Confidence | False-positive modes |
|---|---|---|---|
| Suspected Flipper Zero | SSID/BLE name contains "flipper"; BLE Nordic UART service UUID | Medium / Low | Renamed device won't match; any dev board using NUS matches |
| Suspected Pwnagotchi | SSID/BLE name contains "pwnagotchi" | Medium | Renamed device won't match |
| Suspected ESP32 Device | Espressif OUI + open/WEP AP; BLE name "esp32"; NUS service UUID | Low–Medium | Any Espressif-made consumer product (many exist) shares the OUI |
| Suspected Wi-Fi Pineapple | SSID keyword match ("pineapple") | Medium | Keyword-only; renamed units won't match |
| Suspected Apple AirTag | BLE manufacturer company ID 0x004C + first payload byte 0x12 (Apple's documented "Find My" offline-finding advertisement type) | Medium | Other Apple Find-My-network accessories (not just AirTags) use the same shape |
| Suspected Tile Tracker | BLE manufacturer company ID 0x00C4; BLE name contains "tile" | Medium | Company ID alone isn't Tile-exclusive in all firmware versions |
| Suspected Samsung SmartTag | BLE manufacturer company ID 0x0075; BLE name contains "smarttag" | Low | Samsung phones/earbuds/watches also use company ID 0x0075 |
| Evil-twin suspect (Wi-Fi) | Same SSID observed on ≥2 different BSSIDs with *different* security/encryption types | Heuristic, always "suspect" never "confirmed" | Legitimate enterprise/mesh APs intentionally run multiple BSSIDs; only differing security raises this flag (matching security + different BSSID is flagged as the milder "duplicate SSID") |
| Deauth burst alert | ≥6 deauth/disassoc management frames observed (addr2 match to a known BSSID) within a 10s rolling window | Direct observation of frame counts; the *cause* is still inferred | Some legitimate AP roaming/band-steering behavior sends deauth/disassoc frames too; a burst is suspicious, not proof of an attack |
| Hidden AP | Zero-length SSID in beacon/probe-response | High (this is a direct observation, not a guess) | — |
| Vendor (OUI) | First 3 MAC octets matched against a bundled ~220-entry curated subset of the IEEE OUI registry | N/A (informational) | Table is not exhaustive; randomized/locally-administered addresses (common on modern phones) are correctly reported as "no vendor" rather than guessed |

## What SPECTR never claims

- A device class is never shown without its confidence tier.
- "Suspect"/"likely" language is used throughout the WebUI for anything
  inferred rather than directly observed (SSID text, hidden-ness, and raw
  frame counts are direct observations; everything built from them is
  inference).
- SPECTR does not fingerprint by connecting to or interrogating third-party
  BLE devices' GATT tables — only what's visible in the public advertisement
  is used.
