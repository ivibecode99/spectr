# SPECTR — Architecture

## Module map

```
include/            Public headers for every module (one per .cpp in src/)
src/
  main.cpp           setup()/loop() + the cooperative radio scheduler
  wifi_scanner.cpp    Active AP scanning + promiscuous management-frame sniffing
  ble_scanner.cpp      NimBLE scanning, advertisement parsing
  device_intel.cpp     Classification heuristics + custom signature engine
  oui_database.cpp     Bundled OUI vendor lookup table
  event_manager.cpp    Bounded ring buffer of security/system events
  storage.cpp           NVS-backed settings + custom signature persistence
  net_utils.cpp          DNS/ping/HTTP/gateway/DHCP tools, OUI lookup endpoint
  system_manager.cpp      Chip/resource info, reboot, factory reset, OTA
  web_server.cpp           REST API + WebSocket + static file serving
data/                 WebUI (served from LittleFS): index.html, css/, js/
installer/             ESP Web Tools browser installer page
.github/workflows/      CI: build, merge, deploy to GitHub Pages
```

## The single-radio problem

The ESP32-C3 has one 2.4GHz radio. SPECTR can't do Wi-Fi scanning, Wi-Fi
promiscuous sniffing, and BLE scanning simultaneously — it time-slices them
in `main.cpp`'s `runScheduler()`:

```
WIFI_SCAN (active AP scan, ~1-3s)
   -> WIFI_SNIFF (promiscuous mgmt-frame capture + channel hop, 2.5s)
      -> BLE_SCAN (NimBLE active scan, 3s)
         -> IDLE (400ms, lets the web server/HTTP stack breathe)
            -> repeat
```

Each phase is non-blocking (polled from `loop()`), so the WebUI stays
responsive throughout. This means: a device that appears only briefly may be
missed by one BLE scan window but caught by the next; Wi-Fi deauth detection
only sees traffic during the ~2.5s sniff window of each ~14s cycle, not
continuously. This is a real hardware limitation, not a bug — a
single-radio chip cannot do better without external hardware.

## Data model

`device_record.h` defines `WifiApRecord` and `BleDeviceRecord` — fixed-size
structs stored in fixed-size arrays (`MAX_WIFI_APS` / `MAX_BLE_DEVICES` in
`spectr_config.h`). No dynamic allocation in the hot scanning path: this
bounds worst-case memory use and avoids heap fragmentation during long
monitoring sessions. When a table is full, the stalest entry (oldest
`lastSeen`) is evicted to make room for a new observation.

## Classification is always heuristic

`device_intel.cpp` never asserts certainty. Every classification carries a
`Confidence` (`NONE`/`LOW`/`MEDIUM`/`HIGH`) that the WebUI always renders
next to the class name. See `DETECTION_METHODOLOGY.md` for what each
signature is actually based on.

## What SPECTR deliberately does not do

Both the original and expanded spec explicitly scope SPECTR to passive
observation plus education. The firmware does not transmit deauthentication
frames, broadcast a cloned ("evil twin") access point, run a credential-
harvesting captive portal, or brute-force WPS PINs — even gated behind a
"lab mode" toggle, because the underlying code is the same attack primitive
regardless of UI framing around it. The `#/wifilab` tab analyzes only frames
SPECTR has passively observed; `#/laboratory` is static educational content.
