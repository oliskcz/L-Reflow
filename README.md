# Lyrion

Lyrion is ESP32-S3 firmware for a reflow hotplate controller. It drives a 320x240 ST7789 display with a four-button menu, records temperature profiles to flash, and serves a web UI for live monitoring, profile editing, session logs, and OTA firmware updates.

It does not switch the heater itself. Lyrion reads plate temperature and pulses the buttons on the original hotplate controller, which still handles regulation and safety cutoffs.

[![License](https://img.shields.io/badge/license-MIT-blue?style=flat-square)](LICENSE)
[![Hardware](https://img.shields.io/badge/hardware-ESP32--S3-orange?style=flat-square)](#supported-hardware)
[![Version](https://img.shields.io/badge/version-1.0.0--dev-lightgrey?style=flat-square)](#)

Status: `1.0.0-dev` (experimental). Reflow and bake runs are temperature-tracking sessions; physical heating is still regulated by the stock controller.

## Supported hardware

| Board | MCU / SoC | Flash | Status | Notes |
|---|---|---|---|---|
| Lyrion S3 | ESP32-S3 | 16 MB (for `main/partitions.csv`) | Experimental | Generic ESP32-S3 Dev Module. 8 MB PSRAM strongly recommended. 320x240 ST7789 SPI display, four buttons, one fan output, stock-controller button interface. |

The display framebuffer alone is 320 x 240 x 2 bytes (150 KB). Boards without PSRAM may run out of memory once Wi-Fi is active.

## Requirements

- Arduino IDE 2.x (or `arduino-cli`)
- Espressif `esp32` board package `3.3.x`
- Arduino libraries (install via Library Manager or `arduino-cli lib install`):
  - `Adafruit GFX Library`
  - `Adafruit ST7735 and ST7789 Library`
  - `ArduinoJson` (v7, e.g. `7.4.3`)
  - `WiFiManager` (`2.0.17`)
- [arduino-littlefs-upload](https://github.com/earlephilhower/arduino-littlefs-upload) plugin for Arduino IDE 2.x (to upload the React web UI in `main/data/www`)
- Node.js only if you plan to modify and rebuild `main/web/app.jsx`

`WiFi`, `WebServer`, `ESPmDNS`, `LittleFS`, `Preferences`, `Update`, and `SPI` come bundled with the ESP32 Arduino core and do not need separate installation.

## Flash prebuilt binaries (Releases)

If you do not want to install Arduino IDE or build from source, download the files from the latest GitHub Release and flash them with `esptool` (or upload the app `.bin` via OTA if the board already runs this partition layout).

First-time USB flash (16 MB ESP32-S3, replaces partition table and LittleFS):

```bash
esptool --chip esp32s3 --port COM12 --baud 921600 \
  write-flash \
  0x0 bootloader.bin \
  0x8000 partitions.bin \
  0xe000 boot_app0.bin \
  0x10000 LRC-1.0.0-dev.bin \
  0x610000 littlefs.bin
```

Replace `COM12` with your port (e.g. `/dev/ttyACM0` on Linux or `/dev/cu.usbmodem*` on macOS). Older `esptool` versions use `write_flash` instead of `write-flash`.

If you only want to update the firmware on a board that already uses `main/partitions.csv`, download just `LRC-<version>.bin` and upload it from the web UI's Firmware page (see [OTA firmware updates](#ota-firmware-updates)).

For maintainers cutting a new release, attach these files from the Arduino build folder (and build `littlefs.bin` with `mklittlefs -c main/data -p 256 -b 4096 -s 10420224 littlefs.bin`):

- `LRC-<version>.bin` (renamed from `main.ino.bin`)
- `bootloader.bin` (`main.ino.bootloader.bin`)
- `partitions.bin` (`main.ino.partitions.bin`)
- `boot_app0.bin`
- `littlefs.bin` (React web UI image)

## First-time upload (Arduino IDE)

Do this over USB the first time so the board gets the OTA partition table and the web UI files.

### 1. Install libraries and the LittleFS uploader

In Arduino IDE, open Sketch -> Include Library -> Manage Libraries (or the sidebar Libraries icon) and install:

- Adafruit GFX Library
- Adafruit ST7735 and ST7789 Library
- ArduinoJson (v7)
- WiFiManager

Then install [arduino-littlefs-upload](https://github.com/earlephilhower/arduino-littlefs-upload):

1. Download the latest `.vsix` release from [earlephilhower/arduino-littlefs-upload releases](https://github.com/earlephilhower/arduino-littlefs-upload/releases).
2. Create the plugins folder if it does not exist:
   - Windows: `C:\Users\<you>\.arduinoIDE\plugins\`
   - macOS / Linux: `~/.arduinoIDE/plugins/`
3. Copy the `.vsix` file into that folder and restart Arduino IDE.

### 2. Configure board settings

Open `main/main.ino` in Arduino IDE and set these options under Tools:

- Board: `ESP32S3 Dev Module`
- Flash Size: `16MB (128Mb)`
- Partition Scheme: `Custom` (uses `main/partitions.csv`: two 3 MB OTA app slots plus ~9.9 MB for LittleFS)
- PSRAM: `OPI PSRAM` or `QSPI PSRAM` to match your board (or `Disabled` if your board has none)
- Port: your ESP32-S3 COM/tty port

Do not pick a FATFS scheme or `No FS`. LittleFS and the uploader plugin both require a partition with subtype `spiffs`, which `main/partitions.csv` provides.

If `Custom` does not pick up `main/partitions.csv` right away, close and reopen the sketch after creating or editing the file.

### 3. Flash the firmware

Click Upload. On boot the display shows the Lyrion splash screen, then the home menu. The serial monitor runs at 115200 baud and should print something like:

```text
LYRION
1.0.0-dev
PSRAM: 8388608 bytes
Filesystem: Ready
```

If LittleFS has never been formatted, the firmware auto-formats it on first boot. You can also trigger a format manually from Settings -> Initialize Storage on the device.

### 4. Upload the web UI to LittleFS

The web UI is optional. Without it, the device serves a minimal built-in fallback page from `main/WebAssets.h`. To install the full React UI from `main/data/www`:

1. Close the Serial Monitor (the uploader needs exclusive access to the serial port).
2. Press `Ctrl+Shift+P` (`Cmd+Shift+P` on macOS).
3. Run `Upload LittleFS to Pico/ESP8266/ESP32`.
4. Wait for `Completed upload.`

Uploading LittleFS replaces everything in that partition, including saved custom profiles and session logs. Export any custom profiles from the web UI first if you want to keep them.

## Building with arduino-cli

From the repository root:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32s3:PSRAM=enabled,FlashSize=16M,PartitionScheme=custom main
arduino-cli upload -p COM12 --fqbn esp32:esp32:esp32s3:PSRAM=enabled,FlashSize=16M,PartitionScheme=custom main
```

Replace `COM12` with your port. Add `--output-dir build` to write `main.ino.bin` into `build/` (which is gitignored).

## OTA firmware updates

After the board has been flashed once with `main/partitions.csv`, you can update the firmware over Wi-Fi without plugging in USB.

1. In Arduino IDE, make sure Tools -> Partition Scheme is still set to `Custom`.
2. Run Sketch -> Export Compiled Binary.
3. Find `main.ino.bin` in the sketch's `build/` folder (ignore files with `bootloader`, `partitions`, or `merged` in the name).
4. Open the device web UI at `http://<device-ip>` and sign in with username `admin` and the 8-character password shown on the device's Wi-Fi screen.
5. Go to the Firmware page, select `main.ino.bin`, and click Install firmware.
6. Wait about 20 seconds for the device to reboot, then reload the page.

Notes:

- OTA only updates the firmware (`app0` / `app1`). Changes to `main/data/www` (the web UI files) still need a LittleFS upload over USB.
- The update refuses to start while a session or stock-controller move is active.
- Uploads use plain HTTP protected by HTTP Basic Auth. Only run OTA updates on a network you trust.

## Partition layout (`main/partitions.csv`)

| Name | Type | SubType | Offset | Size | Purpose |
|---|---|---|---|---|---|
| `nvs` | data | nvs | `0x9000` | 20 KB | Calibration offset, saved setpoint, Wi-Fi flag, web password |
| `otadata` | data | ota | `0xe000` | 8 KB | Active OTA slot selection |
| `app0` | app | ota_0 | `0x10000` | 3 MB | Firmware slot A |
| `app1` | app | ota_1 | `0x310000` | 3 MB | Firmware slot B |
| `spiffs` | data | spiffs | `0x610000` | ~9.9 MB | LittleFS filesystem (web UI, custom profiles, CSV logs) |

## Wiring / pinout

Pin definitions live in `main/Config.h`.

| Function | Pin | Notes |
|---|---|---|
| Display CS | 10 | ST7789 SPI |
| Display DC | 9 | |
| Display RST | 14 | |
| Display MOSI | 11 | |
| Display SCK | 12 | |
| Display backlight | 21 | Driven high after init |
| Button BACK | 4 | Input pull-up, active low |
| Button UP | 5 | Input pull-up, active low |
| Button OK | 6 | Input pull-up, active low |
| Button DOWN | 7 | Input pull-up, active low |
| Temperature input | ADC1 / GPIO 1 | 12-bit, 11 dB attenuation, resistor divider front end |
| Fan 1 | 2 | On/off output unless PWM is validated |
| Fan 2 | -1 | Not installed |
| Buzzer | -1 | Not installed |
| Stock controller SET | 15 | Pulsed high |
| Stock controller ENTER | 16 | Pulsed high |
| Stock controller UP | 17 | Pulsed high |
| Stock controller DOWN | 18 | Pulsed high |

The firmware assumes the stock controller button inputs are active high. Verify your controller before connecting it.

## Configuration

Hardware and runtime constants are in `main/Config.h`:

- Temperature front end: `DIVIDER_TOP`, `DIVIDER_BOTTOM`, `TEMP_OFFSET_MV`, `TEMP_MV_PER_C`, `ADC_SCALE`
- Stock-controller pulse timing: `STOCK_PRESS_MS`, `STOCK_GAP_MS`
- Setpoint limits: `STOCK_MIN`, `STOCK_MAX`
- Fan PWM: `FAN_PWM_VALIDATED` (leave `false` until PWM is verified on your fan hardware; when `false`, the fan is on/off only)

Runtime settings stored on the device:

- Wi-Fi is off by default. Open Setup WiFi on the device. The `Lyrion-Setup` AP and the web UI login (`admin`) share the same generated 8-character password, shown on the Wi-Fi screen.
- Temperature offset is set under Calibration -> Temperature Offset.
- Custom profiles are stored in LittleFS. Factory profiles are read-only; duplicate one in the web UI to edit it.
- Stock setpoint is adjusted under Manual. Because there is no readback from the stock controller, Lyrion asks you to sync its tracked value with the stock display first.

## Troubleshooting and safety

- Heating safety: Lyrion does not cut mains power and is not a safety controller. The stock hotplate controller remains responsible for regulation and protection. Do not rely on Lyrion to stop an overheated plate.
- Setpoint drift: there is no physical readback from the stock controller. If a command is cancelled or the stock display is changed by hand, resync in Manual before sending another adjustment.
- `ERROR: Partition entry not found in csv file!` during LittleFS upload: you have a FATFS or `No FS` partition scheme selected. Switch to `Custom` (which uses `main/partitions.csv`) and re-upload both the firmware and LittleFS.
- `esptool` fails with `Invalid value for '<address> <filename>...'`: avoid the `ESP SR 16M` scheme, which passes an unquoted `srmodels.bin` path that breaks when the Windows username contains spaces. Use `Custom` instead.
- Web UI shows the plain single-page JSON editor: the files in `main/data/www` have not been uploaded to LittleFS, or the firmware cannot mount the partition.
- Sensor fault: check the temperature front end and wiring. Processes will not start without a valid reading.
- After changing partition schemes: LittleFS is wiped, so re-upload `main/data/www` and restore any exported profiles. NVS settings usually survive.

## API and layout

REST endpoints (HTTP Basic Auth, username `admin`):

- `GET /api/status` — live temperatures, setpoint estimate, fan output, run state, free storage
- `GET /api/profiles` — list factory and custom profiles
- `POST /api/profiles` — create or update a custom profile (JSON body)
- `DELETE /api/profiles?id=<id>` — delete a custom profile
- `GET /api/logs` — list recorded session IDs
- `GET /api/log?id=<id>` — download a session CSV
- `POST /api/update` — upload a firmware `.bin` for OTA update

Key files:

- `main/main.ino` — entry point, button handling, main loop
- `main/Config.h` — pinout, limits, calibration defaults
- `main/Interface.h` — ST7789 screens and drawing code
- `main/WebInterface.h` — HTTP server, auth, API routes, OTA handler
- `main/WebAssets.h` — minimal built-in fallback page
- `main/Profiles.h` — profile format and validation
- `main/Storage.h` — NVS and LittleFS storage
- `main/web/` — React web UI source (`app.jsx`, `style.css`, `index.html`)
- `main/data/www/` — compiled web UI assets uploaded to LittleFS

## Development

There is no automated test suite. Verify firmware changes by compiling and testing on hardware.

To rebuild the React web UI after editing `main/web/app.jsx` or `main/web/style.css`:

```bash
cd main/web
npm install
npx esbuild app.jsx --bundle --minify --outfile=app.js --define:process.env.NODE_ENV='"production"'
```

Copy `app.js`, `style.css`, and `index.html` from `main/web/` to `main/data/www/`, then run the LittleFS upload again.

## License

MIT. See [LICENSE](LICENSE).
