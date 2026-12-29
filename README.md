# Lyrion Reflow

Lyrion Reflow is an open-source hardware and software kit for DIY closed-loop PCB reflowing. It runs Lyrion Reflow Control on an ESP32-S3 as a mod for a hotplate or reflow oven, reading plate temperature and following solder paste profile graphs.

So far it only exists as a perfboard build; a custom PCB is planned. Firmware `1.0.2` drives a 320x240 ST7789 display, serves a React web UI over Wi-Fi, logs sessions to flash, and pulses the buttons on the stock controller instead of switching mains power.

[![License](https://img.shields.io/badge/license-MIT-blue?style=flat-square)](LICENSE)
[![Hardware](https://img.shields.io/badge/hardware-ESP32--S3-orange?style=flat-square)](#hardware)
[![Release](https://img.shields.io/badge/release-1.0.2-green?style=flat-square)](https://github.com/oliskcz/L-Reflow/releases/tag/v1.0.2)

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

Download the 5 files from the [latest release](https://github.com/oliskcz/L-Reflow/releases/tag/v1.0.2) and flash them over USB with `esptool`:

```bash
esptool --chip esp32s3 --port COM12 --baud 921600 \
  write-flash \
  0x0 bootloader.bin \
  0x8000 partitions.bin \
  0xe000 boot_app0.bin \
  0x10000 LRC-1.0.2.bin \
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

## Calibration (`Tools -> Calibration`)

The device includes a guided, non-softlocking 8-step checklist under `Tools -> Calibration`. You can run steps in any order, skip any step, and press `BACK` at any time to return to the checklist.

1. Stock Min Limit: Set the lowest setpoint your stock hotplate controller accepts (default `50 °C`, adjustable `0–150 °C`, saved in NVS). This prevents setpoint desync when cooling down.
2. Sync Stock Set: Enter the exact `SET` value currently shown on the stock controller's display (not the measured plate temperature). Required after reboot or manual button presses on the stock unit.
3. Sensor Check: Verify the live ADC millivolt reading and raw temperature against room temperature.
4. Temp Offset: Attach a reference thermocouple to the center of the plate, heat to a working temperature (`150–200 °C`), wait for `STABLE` (`|rate| <= 0.3 °C/s`), match the reference temperature, and save to NVS.
5. Heating Rate: Record a heat-up from near ambient to ~`260 °C` and download the CSV from the web UI (`Sessions` tab) to measure dead time and max heating rate (°C/s).
6. Passive Cool: Automatically sets the fan OFF. Cool from ~`230 °C` to measure natural overshoot and passive cooling rate.
7. Fan Cooling: Automatically sets the fan to 100%. Repeat from ~`230 °C` to verify the fan can match your profile's cooldown slope.
8. Step Verify: Runs the built-in `40 -> 60 -> 80 -> 40 °C` Device Test to verify closed-loop PID tracking, setpoint moves, and fan response before reflowing a real PCB.

After calibration, tune `CTRL_LOOKAHEAD_S`, `CTRL_KP`, `CTRL_KI`, `CTRL_KD`, `FAN_ON_ERROR_C`, `FAN_OFF_ERROR_C`, and `FAN_FULL_ERROR_C` in `main/Config.h` if needed.

## Heat Curve Tuning Guide

Every hotplate has different thermal mass, heating power, and cooling airflow. To match the PID, filter, and factory reflow curves to your specific build:

### 1. Record 4 baseline CSV logs

Download each session from the web UI (`Sessions` tab):

1. **Heating Rate** (`Tools -> Calibration -> 5. Heating Rate`): Start near room temperature and heat up to ~`260 °C`, wait ~30 s at peak so steady-state sensor noise can be measured, then stop.
2. **Passive Cool** (`Tools -> Calibration -> 6. Passive Cool`): Fan automatically turns OFF. Let the plate cool naturally from ~`230–260 °C` down to `< 60 °C`.
3. **Fan Cooling** (`Tools -> Calibration -> 7. Fan Cooling`): Fan automatically turns to 100%. Cool from ~`230 °C` down to `< 60 °C`.
4. **Dry Reflow Test** (no PCB or solder paste): Run `Stock Sync` on the Home screen, start a low-temp profile (e.g. `ChipQuik TS391LT50`), and let it complete. Verify the footer says `AUTO LOOP` and watch how closely `measured_c` follows `target_c` and whether `fan1_pct` reaches `100%` during cooling.

### 2. Analyze the curves (choose Option A or Option B)

- **Option A — Run the included Python script** (zero extra packages, Python 3.8+):

  ```bash
  python tools/tune_thermal.py lyrion-3.csv lyrion-4.csv lyrion-6.csv lyrion-8.csv
  ```

  The script auto-detects each log's role from its header, computes peak heating rate, steady-state noise, Newton cooling fits ($T_{\text{amb}}$, $\tau$, RMSE), passive vs. active speedup, per-stage reflow RMSE/fan duty, and prints ready-to-paste `main/Config.h` values plus realistic cooling durations for `main/Profiles.h`.

- **Option B — Hand the CSVs to an AI assistant**: Upload all 4 CSV files along with `main/Config.h`, `main/Hardware.h`, and `main/Profiles.h`, and ask it to analyze the heating/cooling limits, noise level, and reflow tracking errors and propose adjusted values.

### 3. Re-test after editing

Apply the updated constants in `main/Config.h` (and profile cooling segments in `main/Profiles.h`), re-flash firmware, and run one more dry reflow test to confirm tight peak tracking and full cooling performance before placing a real PCB on the plate.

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
