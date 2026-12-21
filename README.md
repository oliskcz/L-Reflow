# Lyrion

Lyrion is the firmware for an ESP32-S3 reflow hotplate controller. It drives a 320x240 ST7789 display with a four-button menu, records temperature profiles, and serves a browser interface for live status, profile editing, and session logs. It does not switch the heater itself: it monitors the plate and presses the buttons on the original hotplate controller.

[![License](https://img.shields.io/badge/license-MIT-blue?style=flat-square)](LICENSE)
[![Hardware](https://img.shields.io/badge/hardware-ESP32--S3-orange?style=flat-square)](#supported-hardware)

Version: `1.0.0-dev`. This is a development firmware. Reflow and bake runs are temperature-monitoring sessions; the stock controller still regulates the heat.

## Supported hardware

| Board / revision | MCU / SoC | Flash | Status | Notes |
|---|---|---|---|---|
| Lyrion S3 | ESP32-S3 | 4 MB minimum | Experimental | Generic ESP32-S3 Dev Module. PSRAM strongly recommended. 320x240 ST7789 SPI display, four buttons, one fan output, stock-controller button interface. |

The display buffer alone is 320 x 240 x 2 bytes, so a board without PSRAM may run out of memory once Wi-Fi is enabled.

## Requirements

- Arduino IDE 2.x or `arduino-cli`
- ESP32 Arduino core `3.3.12` (Espressif `esp32` board package)
- Libraries:
  - Adafruit GFX Library
  - Adafruit ST7735 and ST7789 Library
  - ArduinoJson `7.4.3`
  - WiFiManager `2.0.17`
- Node.js only if you want to rebuild the React web interface

## Build

From the repository root:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32s3:PSRAM=enabled main
```

In the Arduino IDE, open `main/main.ino`, select **ESP32S3 Dev Module**, enable PSRAM (QSPI or OPI to match your board), and pick a partition scheme with at least 1.3 MB for the application.

The compiled binary is written to the build output directory as `main.ino.bin`. Add `--output-dir build` if you want it in the repository; `build/` is gitignored.

## Flash and verify

```bash
arduino-cli upload -p COM3 --fqbn esp32:esp32:esp32s3:PSRAM=enabled main
```

Replace `COM3` with your port. On boot the display shows the Lyrion splash, then the home menu. The serial console runs at 115200 baud and prints:

```text
LYRION
1.0.0-dev
PSRAM: 8388608 bytes
Filesystem: Ready
```

The PSRAM size depends on your board. `Filesystem: Not mounted` means LittleFS has not been initialized; use **Settings -> Initialize Storage** on the device.

The full web interface is optional. `main/data/www` contains the compiled frontend; upload it to LittleFS with an Arduino IDE LittleFS upload tool if you want the React UI. Without it, the firmware serves the built-in page from `WebAssets.h`.

## Wiring / pinout

All pin assignments are in `main/Config.h`.

| Function | Pin | Notes |
|---|---|---|
| Display CS | 10 | ST7789 SPI |
| Display DC | 9 | |
| Display RST | 14 | |
| Display MOSI | 11 | |
| Display SCK | 12 | |
| Display backlight | 21 | Driven high after initialization |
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

The firmware assumes the stock controller's button inputs are active high. Check your controller before connecting it.

## Configuration

Most hardware and runtime constants live in `main/Config.h`:

- Temperature front-end constants (`DIVIDER_TOP`, `DIVIDER_BOTTOM`, `TEMP_OFFSET_MV`, `TEMP_MV_PER_C`, `ADC_SCALE`)
- Stock-controller pulse timing (`STOCK_PRESS_MS`, `STOCK_GAP_MS`)
- Setpoint limits (`STOCK_MIN`, `STOCK_MAX`)
- Fan PWM support (`FAN_PWM_VALIDATED`). Leave this false until PWM has been verified on the actual fan hardware; when false the fan is on/off only.
- Storage and profile limits

Runtime settings:

- **Wi-Fi** is off by default. Open **Setup WiFi** on the device. The `Lyrion-Setup` access point and the web login (`admin`) use the same generated 8-character password, shown on the Wi-Fi screen.
- **Temperature offset** is set under **Calibration -> Temperature Offset**, or through the web interface.
- **Profiles** are stored in LittleFS. Factory profiles are read-only; custom profiles can be created, edited, imported, and exported from the web interface.
- **Setpoint** for the stock controller is changed under **Manual**. There is no readback from the stock controller, so it asks you to match the value shown on its own display.

## Troubleshooting and safety

- **Heating safety:** Lyrion does not cut mains power and is not a safety controller. The original hotplate controller remains responsible for regulation and protection. Do not rely on Lyrion to stop an overheated plate.
- **Setpoint verification:** the stock controller has no physical readback. If a stock command is cancelled or the display was changed by hand, verify the setpoint on the stock controller before running another relative adjustment.
- **Sensor invalid or `SENSOR FAULT`:** check the temperature front end and wiring. A process will not start without a valid reading.
- **Display failure:** the firmware still starts the web server if Wi-Fi is already configured; check the serial log. Without a display and without Wi-Fi, there is no local way to configure the device.
- **Fan:** the output has no RPM feedback. `FAN_PWM_VALIDATED` must stay false unless your fan and drive circuit are known to support PWM.
- **After reflashing:** calibration offset and saved setpoint live in NVS and usually survive, but verify them before a real reflow.

## Documentation

- REST API: `GET /api/status`, `GET|POST|DELETE /api/profiles`, `GET /api/logs`, `GET /api/log?id=<session>`
- Device screens and drawing code: `main/Interface.h`
- Web server and routes: `main/WebInterface.h`
- Profile format and validation: `main/Profiles.h`
- Storage layout (NVS + LittleFS): `main/Storage.h`
- React frontend source: `main/web`

## Development

There is no automated test suite. Changes are verified by compiling and by running on hardware:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32s3:PSRAM=enabled main
```

The frontend source is `main/web/app.jsx`; the prebuilt assets live in `main/data/www`. `web/node_modules` and the local `research` folder are gitignored.

## License

MIT. See [LICENSE](LICENSE).
