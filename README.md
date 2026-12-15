# SPECTR
password: 1234 - network name: SPECTR-XXXX
**Wireless Security & Intelligence** — a passive Wi-Fi/BLE monitoring and
device-intelligence firmware for the ESP32-C3 SuperMini, with a browser-based
WebUI and no additional hardware required.

> *See what's transmitting.*

SPECTR is a defensive wireless monitoring tool. It discovers and classifies
nearby Wi-Fi access points and BLE devices, detects suspicious patterns
(evil-twin SSIDs, deauthentication bursts, possible Bluetooth trackers), and
gives you network-utility and education tools — all from a dark, neon-green
WebUI served directly from the device at `http://192.168.4.1`.

It does **not** implement Wi-Fi/BLE jamming, deauthentication transmission,
credential capture, password cracking, or rogue-AP attacks. See
[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md#what-spectr-deliberately-does-not-do)
for why, and [`docs/DETECTION_METHODOLOGY.md`](docs/DETECTION_METHODOLOGY.md)
for exactly what each detection is based on.

## Install (no software needed)

1. Open the [browser installer](https://ivibecode99.github.io/spectr/) in
   **desktop Chrome or Edge** (Web Serial isn't supported elsewhere).
2. Plug the ESP32-C3 SuperMini in over USB, click **Connect & Install SPECTR**,
   pick the serial port.
3. After it reboots, join Wi-Fi network **SPECTR-XXXX** (password printed on
   first boot / set in Settings) and open **http://192.168.4.1**.

Every push to `main` rebuilds the firmware and republishes the installer via
GitHub Actions (`.github/workflows/build.yml`) — the hosted installer is
always built from this repository's current `main`, not hand-uploaded.

## Build it yourself

No local PlatformIO install needed if you just want the latest build — grab
`spectr-c3-factory.bin` + `manifest.json` from the latest successful run's
**Actions → spectr-firmware** artifact, or use the hosted installer above.

To build locally:
```
pip install platformio
pio run -e spectr-c3          # firmware
pio run -e spectr-c3 -t buildfs   # WebUI filesystem image
pio run -e spectr-c3 -t upload    # flash over USB
pio run -e spectr-c3 -t uploadfs  # flash the WebUI filesystem
```

## Hardware

ESP32-C3 SuperMini. No GPS, no LoRa, no Bluetooth Classic, no external radio
modules — everything runs on the chip's built-in 2.4GHz Wi-Fi/BLE radio. See
[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md#the-single-radio-problem) for
how SPECTR schedules scanning given there's only one radio.

## WebUI tour

| Tab | What it does |
|---|---|
| Overview | Live dashboard: device counts, channel congestion, recent detections |
| Wi-Fi | Access point table: SSID/BSSID/channel/RSSI/security/vendor, favorites, notes |
| Wi-Fi Lab | Passive deauth/disassoc analysis + a transparent network security score |
| Bluetooth | BLE device table: name/address/RSSI/manufacturer data/class |
| Detection | Live event timeline with severity filters + a monitoring on/off switch |
| Intelligence | Classified-device browser + custom signature editor |
| Security | Security overview, baseline snapshot/comparison, incident CSV/JSON export |
| Recon | Gateway/DHCP info, DNS lookup, ping, HTTP header inspector |
| Education | Short, accurate explainers on Wi-Fi/BLE security concepts |
| Utilities | IPv4/CIDR calculator, MAC/OUI tools, encoders, hash calculator, QR generator, UUID/timestamp tools, password-strength estimator, text diff, regex tester, port reference |
| Logs | Full event history, search, CSV/JSON export |
| System | Chip/firmware info, config backup/restore, OTA update, reboot/factory reset |
| Settings | AP config, WebUI password, optional internet uplink, scan intervals, alerts |

## Known limitations (hardware-constrained, not bugs)

- **One radio.** Wi-Fi scanning, Wi-Fi sniffing, and BLE scanning are
  time-sliced, not simultaneous — see Architecture doc.
- **DNS/ping/HTTP tools need an uplink.** The device's own AP has no internet
  route by itself; configure an optional uplink Wi-Fi network in Settings.
- **OUI database is a curated ~220-entry subset**, not the full IEEE
  registry (tens of thousands of entries wouldn't fit comfortably alongside
  everything else in 4MB of flash).
- **No hardware hands-on testing has been done on physical SuperMini units
  as part of this build** — compilation is verified by GitHub Actions on
  every push, but final flashing/RF behavior should be confirmed on your own
  board before relying on it. The one-click browser installer is the
  recommended first install for exactly this reason: if something's off,
  re-flashing is one click away.

## License

See `data/js/vendor/LICENSE-*.txt` for the bundled QR-code and MD5 JavaScript
libraries (both MIT). Project code otherwise unlicensed pending your choice
— add a LICENSE file if you plan to distribute this.
