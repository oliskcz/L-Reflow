# Lyrion Reflow

Lyrion Reflow is an open-source hardware and software kit for DIY closed-loop PCB reflowing. It runs **Lyrion Reflow Control** on an ESP32-S3 as a mod for a hotplate or reflow oven, reading plate temperature and following solder paste profile graphs.
Lyrion Reflow is an open-source hardware and software kit for DIY closed-loop PCB reflowing. It runs Lyrion Reflow Control on an ESP32-S3 as a mod for a hotplate or reflow oven, reading plate temperature and following solder paste profile graphs.

So far it only exists as a perfboard build; a custom PCB is planned. Firmware `1.0.0` drives a 320x240 ST7789 display, serves a React web UI over Wi-Fi, logs sessions to flash, and pulses the buttons on the stock controller instead of switching mains power.

[![License](https://img.shields.io/badge/license-MIT-blue?style=flat-square)](LICENSE)
[![Hardware](https://img.shields.io/badge/hardware-ESP32--S3-orange?style=flat-square)](#hardware)
[![Release](https://img.shields.io/badge/release-1.0.0-green?style=flat-square)](https://github.com/oliskcz/L-Reflow/releases/tag/v1.0.0)

![BYA 1010 hotplate modded with the Lyrion Reflow ESP32-S3 prototype](assets/hotplate-mod-bench.jpg)

More build photos (wiring, stock controller mod, display and ESP32 boards, fan) are in [`assets/`](assets/).

## Features

Device UI (320x240 ST7789, 4 buttons):
- 6-item Home menu (no scrolling): Reflow, Bake, Manual, Live Graph, Tools, System.
- Tools submenu: Preheater, Device Test, Simulation, Fan Control, Calibration (offset + thermal tests), History.
- System submenu: Setup WiFi (large IP and web password display) and Settings.
- Live temperature strip with `! HOT` warning above 50 °C, rate (°C/s), fan status, and Wi-Fi dot on every screen.
- Profile preview with highlighted profile strip, peak/duration callout, live graph, and stage indicators (`Preheat`, `Soak`, `Reflow`, `Cool`).
- 5 color themes (Green, Blue, Red, Yellow, Orange), PWM brightness (`25 / 50 / 75 / 100%`), toggleable footer hints, and 5 languages (`EN`, `ES`, `RU`, `ZH`, `SK`) rendered natively via `U8g2_for_Adafruit_GFX`. All settings persist in NVS.
- Instant start on OK (no confirmation popups for tracking, recording, simulation, or manual setpoint moves).

Web UI (React, served from LittleFS):
- 4 tabs: Monitor, Profiles, Sessions, System.
- Automatic theme and language sync with the device via `GET /api/status` (all 5 languages).
- Monitor: hero plate temperature readout, KPI grid (estimated setpoint, target, fan, session state, elapsed, time above liquidus), and interactive hover/touch graph.
- Profiles: Reflow, Bake, and Device Test in one editor with draggable graph points, dynamic axis scaling, left-click to add points, right-click to remove points, Undo/Redo (`Ctrl+Z` / `Ctrl+Shift+Z`), flat 2-point Bake hold, simple/advanced Reflow table, inline validation highlighting, time scaling, JSON import/export, and live curve overlay.
- Sessions: inline CSV graph preview with mode, peak, duration, and sample count, refresh button, and CSV download.
- System: grouped diagnostics (Sensor, Runtime, System) and over-the-air (OTA) firmware upload with drag-and-drop and progress bar.

## Hardware

| Build | MCU | Flash | Status | Notes |
|---|---|---|---|---|
| Perfboard prototype | ESP32-S3 | 16 MB | Experimental | 8 MB PSRAM strongly recommended. ST7789 320x240 SPI display, 4 buttons, 1 fan output, stock-controller button mod. |
| Custom PCB | ESP32-S3 | — | Planned | Not designed yet. |

## Flash prebuilt binaries (Releases)

Download the 5 files from the [latest release](https://github.com/oliskcz/L-Reflow/releases/tag/v1.0.0) and flash them over USB with `esptool`:

```bash
esptool --chip esp32s3 --port COM12 --baud 921600 \
  write-flash \
  0x0 bootloader.bin \
  0x8000 partitions.bin \
  0xe000 boot_app0.bin \
  0x10000 LRC-1.0.0.bin \
  0x610000 littlefs.bin
```

Replace `COM12` with your port (`/dev/ttyACM0`, `/dev/cu.usbmodem*`). Older `esptool` uses `write_flash`.

If your board already runs this partition layout, you only need `LRC-<version>.bin` via [OTA](#ota-firmware-updates).

## Build and upload (Arduino IDE)

Requirements:
- Arduino IDE 2.x with Espressif `esp32` core `3.3.x`
- Libraries (Library Manager): `Adafruit GFX Library`, `Adafruit ST7735 and ST7789 Library`, `U8g2_for_Adafruit_GFX`, `ArduinoJson` (v7), `WiFiManager`
- [arduino-littlefs-upload](https://github.com/earlephilhower/arduino-littlefs-upload) plugin (drop the `.vsix` from releases into `~/.arduinoIDE/plugins/` and restart Arduino IDE)

1. Open `main/main.ino`. Under Tools set:
   - Board: `ESP32S3 Dev Module`
   - Flash Size: `16MB (128Mb)`
   - Partition Scheme: `Custom` (uses `main/partitions.csv`: two 3 MB OTA slots + ~9.9 MB LittleFS)
   - PSRAM: `OPI PSRAM` or `QSPI PSRAM` to match your board
2. Click Upload. LittleFS auto-formats on first boot.
3. To install the full React web UI from `main/data/www` (optional; without it a basic fallback page loads from `WebAssets.h`): close Serial Monitor, press `Ctrl+Shift+P`, and run `Upload LittleFS to Pico/ESP8266/ESP32`.

Uploading LittleFS wipes custom profiles and CSV logs.

Or with `arduino-cli`:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32s3:PSRAM=enabled,FlashSize=16M,PartitionScheme=custom main
arduino-cli upload -p COM12 --fqbn esp32:esp32:esp32s3:PSRAM=enabled,FlashSize=16M,PartitionScheme=custom main
```

## OTA firmware updates

Once flashed with `main/partitions.csv`, you can update firmware over Wi-Fi:

1. In Arduino IDE run Sketch -> Export Compiled Binary and grab `main.ino.bin` (or download `LRC-<version>.bin` from Releases).
2. Open `http://<device-ip>` and sign in as `admin` with the 8-character password shown on the device's Wi-Fi screen.
3. Go to Firmware, pick the `.bin`, click Install firmware, and wait ~20s for reboot.
3. Go to System -> Firmware, pick the `.bin`, click Install firmware, and wait ~20s for reboot.

OTA updates the firmware only (web UI changes in `main/data/www` still need a LittleFS USB upload). Stop any active session first, and only use it on a trusted network.

## Pinout (`main/Config.h`)

| Function | Pin | Notes |
|---|---|---|
| Display CS / DC / RST / MOSI / SCK / BL | 10 / 9 / 14 / 11 / 12 / 21 | ST7789 SPI |
| Buttons BACK / UP / OK / DOWN | 4 / 5 / 6 / 7 | Input pull-up, active low |
| Temperature input | GPIO 1 (ADC1) | 12-bit, resistor divider front end |
| Fan 1 | 2 | On/off unless `FAN_PWM_VALIDATED` is true |
| Stock SET / ENTER / UP / DOWN | 15 / 16 / 17 / 18 | Pulsed high |

## Notes and troubleshooting

- Safety: Lyrion Reflow Control does not cut mains power. The stock hotplate or oven controller remains responsible for regulation and thermal protection.
- Setpoint drift: there is no readback from the stock controller. If you cancel a move or adjust the stock unit by hand, resync in Manual.
- `Partition entry not found` in LittleFS uploader: switch Partition Scheme to `Custom` and re-upload both firmware and LittleFS.
- `esptool` space-in-path error on Windows: avoid `ESP SR 16M` (unquoted `srmodels.bin`). Use `Custom`.
- Plain JSON web page instead of React UI: `main/data/www` hasn't been uploaded to LittleFS yet.
- Web UI rebuild: in `main/web/`, run `npm install` then `npx esbuild app.jsx --bundle --minify --outfile=app.js --define:process.env.NODE_ENV='"production"'` and copy `app.js`, `style.css`, `index.html` to `main/data/www/`.

## API

HTTP Basic Auth (`admin` + device web password): `GET /api/status`, `GET|POST|DELETE /api/profiles`, `GET /api/logs`, `GET /api/log?id=<id>`, `POST /api/update`.

## License

MIT. See [LICENSE](LICENSE).
