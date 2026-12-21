#include "Config.h"
#include "Hardware.h"
#include "Profiles.h"
#include "Storage.h"
#include "Runtime.h"
#include "Interface.h"
#include "WebInterface.h"

Hardware hardware;
ProfileManager profiles;
Storage storage;
Runtime runtime;
Interface ui;
WebInterface web;

bool displayReady = false;

uint32_t lastSensor = 0;
uint32_t lastRender = 0;

uint32_t wifiConnectStarted = 0;
uint32_t wifiDisableStarted = 0;  

bool wifiDisableConfirm = false;

uint32_t shiftLimitMessageAt = 0;

void openProcess(
  Screen screen,
  Mode mode,
  bool simulation = false
);

void handleKey(Key key);
void handleProcessKey(Key key);
void handleSettingsKey(Key key);
void handleCalibrationKey(Key key);

void updateWifiState();
void shiftPreview(int direction);
int sessionIdAt(int index);

void setup() {
  Serial.begin(115200);

  hardware.begin();

  storage.begin();

  hardware.setCalibration(storage.offset);

  hardware.estimatedSetpoint =
    storage.savedSetpoint;

  profiles.begin();
  storage.loadProfiles(profiles);

  if (
    storage.savedProfile < profiles.count &&
    profiles.items[storage.savedProfile].mode ==
      Mode::REFLOW
  ) {
    ui.selectedProfile = storage.savedProfile;
  }

  ui.manualTarget =
    hardware.estimatedSetpoint;

  displayReady = ui.begin();
  ui.setTheme(storage.themeIndex);
  ui.showHints = storage.showHints;
  ui.setBrightness(storage.brightness);
  ui.setLang(storage.langIndex);

  if (!displayReady) {
    hardware.stockRelease();

    Serial.println(
      "Display initialization failed."
    );
  }

  web.begin(
    hardware,
    runtime,
    storage,
    profiles
  );

  ui.setupPassword = web.password;

  if (displayReady) {
    ui.open(Screen::HOME);

    ui.render(
      hardware,
      runtime,
      profiles,
      storage
    );
  }

  Serial.println();
  Serial.println("LYRION");
  Serial.println(LYRION_VERSION);

  Serial.printf(
    "PSRAM: %lu bytes\n",
    (unsigned long)ESP.getPsramSize()
  );

  Serial.printf(
    "Filesystem: %s\n",
    storage.filesystemReady ? "Ready" : "Not mounted"
  );
}

void loop() {
  uint32_t now = millis();

  if (!displayReady) {
    hardware.stockRelease();

    // Keep the web dashboard's reading live even
    // without a display.
    if (now - lastSensor >= SENSOR_INTERVAL_MS) {
      lastSensor = now;
      hardware.sampleTemperature(now);
    }

    web.update();

    delay(50);

    return;
  }

  hardware.updateStock(now);

  Key key = hardware.readButtons(now);

  if (hardware.stockBusy) {
    // Keep display transfers and network operations
    // out of timing-sensitive button pulses, while still
    // monitoring sensor faults.
    if (key == Key::BACK) {
      hardware.cancelStock();

      ui.sendingStock = false;

      ui.showMessage("CANCELLED - VERIFY STOCK SET");
    }

    if (now - lastSensor >= SENSOR_INTERVAL_MS) {
      lastSensor = now;
      hardware.sampleTemperature(now);
      runtime.update(now, hardware, storage);
    }

    delay(1);

    return;
  }

  if (hardware.stockCompleted) {
    hardware.stockCompleted = false;

    ui.sendingStock = false;

    storage.saveSetpoint(
      hardware.estimatedSetpoint
    );

    ui.showMessage("SETPOINT UPDATED");
  }

  if (now - lastSensor >= SENSOR_INTERVAL_MS) {
    lastSensor = now;
    hardware.sampleTemperature(now);
  }

  runtime.update(now, hardware, storage);

  if (key != Key::NONE) {
    handleKey(key);
    ui.dirty = true;
  }

  if (hardware.stockBusy) return;

  web.update();

  ui.portalActive = web.portalActive;

  if (ui.screen == Screen::WIFI) {
    updateWifiState();
  }

  now = millis();

  uint32_t renderInterval =
    runtime.running() ? 250 : 1000;

  if (
    ui.dirty ||
    now - lastRender >= renderInterval
  ) {
    lastRender = now;

    ui.render(
      hardware,
      runtime,
      profiles,
      storage
    );
  }

  delay(1);
}

// Expire Wi-Fi connect attempts and the two-press disable
// confirmation while the Wi-Fi screen is visible, so the
// feedback does not depend on another key press.
void updateWifiState() {
  if (wifiConnectStarted) {
    if (WiFi.status() == WL_CONNECTED) {
      wifiConnectStarted = 0;
    } else if (
      millis() - wifiConnectStarted >= 15000
    ) {
      wifiConnectStarted = 0;

      ui.showMessage("WIFI CONNECT FAILED");
    }
  }

  if (
    wifiDisableConfirm &&
    millis() - wifiDisableStarted > 3000
  ) {
    wifiDisableConfirm = false;
    wifiDisableStarted = 0;
  }
}

void openProcess(
  Screen screen,
  Mode mode,
  bool simulation
) {
  runtime.timeScale = 100;

  Profile selected;

  if (
    mode == Mode::GRAPH ||
    mode == Mode::CHARACTERIZE
  ) {
    selected.mode = mode;

    strlcpy(
      selected.name,
      mode == Mode::GRAPH
      ? "Temperature monitor"
      : "Thermal characterization",
      sizeof(selected.name)
    );

    selected.count = 2;
    selected.points[0] = {0, 0};
    selected.points[1] = {300, 0};
  } else if (mode == Mode::PREHEATER) {
    selected.mode = mode;

    strlcpy(
      selected.name,
      "PCB Preheater",
      sizeof(selected.name)
    );

    selected.count = 2;

    selected.points[0] = {
      0, (float)ui.preheatTarget
    };

    selected.points[1] = {
      1800, (float)ui.preheatTarget
    };
  } else {
    int index = profiles.first(mode);

    if (
      mode == Mode::REFLOW &&
      storage.savedProfile < profiles.count &&
      profiles.items[storage.savedProfile].mode ==
        Mode::REFLOW
    ) {
      index = storage.savedProfile;
    }

    if (index < 0) {
      ui.showMessage("NO PROFILE");
      return;
    }

    ui.selectedProfile = index;
    selected = profiles.items[index];
  }

  runtime.preview(
    mode,
    selected,
    simulation
  );

  ui.open(screen);
}

// Starts tracking, recording or simulation immediately
// when OK is pressed, without a confirmation screen.
void startProcess() {
  runtime.requestConfirmation();

  if (
    runtime.start(
      millis(),
      hardware,
      storage
    )
  ) {
    ui.previewEditing = false;
    return;
  }

  // start() leaves the state in CONFIRM when it was
  // refused (stock controller busy); go back to preview.
  runtime.cancelConfirmation();

  ui.showMessage(
    hardware.stockBusy
      ? "DEVICE BUSY"
      : "CHECK TEMPERATURE SENSOR"
  );
}

void handleKey(Key key) {
  int direction =
    key == Key::UP ? -1 :
    key == Key::DOWN ? 1 : 0;

  switch (ui.screen) {
    case Screen::HOME: {
      if (direction) {
        ui.moveHome(direction);
      }

      if (key != Key::OK) break;

      switch (ui.cursor) {
        case 0:
          openProcess(
            Screen::REFLOW,
            Mode::REFLOW
          );
          break;

        case 1:
          openProcess(
            Screen::BAKE,
            Mode::BAKE
          );
          break;

        case 2:
          ui.manualTarget =
            hardware.estimatedSetpoint;

          ui.open(Screen::MANUAL);
          break;

        case 3:
          openProcess(
            Screen::GRAPH,
            Mode::GRAPH
          );
          break;

        case 4:
          ui.open(Screen::TOOLS);
          break;

        case 5:
          ui.open(Screen::SYSTEM);
          break;
      }

      break;
    }

    case Screen::TOOLS: {
      if (direction) {
        ui.subCursor = (ui.subCursor + direction + 6) % 6;
      }

      if (key == Key::BACK) {
        ui.open(Screen::HOME);
        break;
      }

      if (key != Key::OK) break;

      switch (ui.subCursor) {
        case 0:
          openProcess(
            Screen::PREHEATER,
            Mode::PREHEATER
          );
          break;

        case 1:
          openProcess(
            Screen::DEVICE_TEST,
            Mode::DEVICE_TEST
          );
          break;

        case 2:
          openProcess(
            Screen::SIMULATION,
            Mode::REFLOW,
            true
          );
          break;

        case 3:
          ui.open(Screen::FAN);
          break;

        case 4:
          ui.open(Screen::CALIBRATION);
          break;

        case 5:
          ui.open(Screen::HISTORY);
          break;
      }

      break;
    }

    case Screen::SYSTEM: {
      if (direction) {
        ui.subCursor = (ui.subCursor + direction + 2) % 2;
      }

      if (key == Key::BACK) {
        ui.open(Screen::HOME);
        break;
      }

      if (key != Key::OK) break;

      switch (ui.subCursor) {
        case 0:
          ui.open(Screen::WIFI);
          break;

        case 1:
          ui.open(Screen::SETTINGS);
          break;
      }

      break;
    }

    case Screen::REFLOW:
    case Screen::BAKE:
    case Screen::DEVICE_TEST:
    case Screen::PREHEATER:
    case Screen::GRAPH:
    case Screen::SIMULATION:
    case Screen::CHARACTERIZE:
      handleProcessKey(key);
      break;

    case Screen::MANUAL: {
      if (key == Key::BACK) {
        ui.open(Screen::HOME);
        break;
      }

      if (!hardware.stockKnown) {
        if (key == Key::OK) {
          ui.reference =
            hardware.estimatedSetpoint;

          ui.open(Screen::STOCK_SYNC);
        }

        break;
      }

      if (direction) {
        ui.manualTarget = constrain(
          ui.manualTarget - direction * 5,
          STOCK_MIN,
          STOCK_MAX
        );
      }

      // OK sends the new setpoint immediately; there is no
      // separate confirmation step.
      if (
        key == Key::OK &&
        !ui.sendingStock &&
        !hardware.stockBusy
      ) {
        {
          ui.manualConfirm = false;

          if (ui.manualTarget ==
              hardware.estimatedSetpoint) {
            ui.showMessage("NO CHANGE");
            break;
          }

          int steps = abs(
            ui.manualTarget -
            hardware.estimatedSetpoint
          );

          uint32_t estimatedSeconds =
            (
              steps *
              (STOCK_PRESS_MS + STOCK_GAP_MS) +
              999
            ) / 1000;

          ui.sendingStock = true;

          // Render before starting time-sensitive pulses.
          ui.showMessage(
            "SENDING " + String(steps) +
            " STEPS ~" + String(estimatedSeconds) +
            "S - BACK CANCEL",
            60000
          );

          ui.render(
            hardware,
            runtime,
            profiles,
            storage
          );

          if (
            !hardware.startStockMove(
              ui.manualTarget
            )
          ) {
            ui.sendingStock = false;

            ui.showMessage("COMMAND NOT STARTED");
          }
        }
      }

      break;
    }

    case Screen::STOCK_SYNC: {
      if (direction) {
        ui.reference = constrain(
          ui.reference - direction,
          STOCK_MIN,
          STOCK_MAX
        );
      }

      if (key == Key::OK) {
        hardware.synchronizeStock(ui.reference);

        storage.saveSetpoint(ui.reference);

        ui.manualTarget = ui.reference;

        ui.open(Screen::MANUAL);

        ui.showMessage("SETPOINT CONFIRMED");
      }

      if (key == Key::BACK) {
        ui.open(Screen::MANUAL);
      }

      break;
    }

    case Screen::CALIBRATION:
    case Screen::OFFSET:
      handleCalibrationKey(key);
      break;

    case Screen::FAN: {
      if (key == Key::UP) {
        hardware.setFan(0, 100);
      }

      if (key == Key::DOWN) {
        hardware.setFan(0, 0);
      }

      if (key == Key::BACK) {
        ui.open(Screen::TOOLS);
      }

      break;
    }

    case Screen::WIFI: {
      if (key == Key::BACK) {
        if (web.portalActive) {
          web.stopPortal();
        }

        wifiConnectStarted = 0;
        wifiDisableStarted = 0;
        wifiDisableConfirm = false;

        ui.open(Screen::SYSTEM);
        break;
      }

      if (key == Key::OK && !web.portalActive) {
        wifiConnectStarted = 0;
        wifiDisableStarted = 0;
        wifiDisableConfirm = false;

        web.startPortal();
      }

      if (key == Key::UP && !web.portalActive) {
        if (WiFi.status() == WL_CONNECTED) {
          ui.showMessage("WIFI CONNECTED");
        } else {
          web.connectSaved();

          wifiConnectStarted = millis();

          ui.showMessage("CONNECTING");
        }
      }

      if (key == Key::DOWN && !web.portalActive) {
        if (wifiDisableConfirm) {
          web.disableWifi();

          wifiConnectStarted = 0;
          wifiDisableStarted = 0;
          wifiDisableConfirm = false;

          ui.showMessage("WIFI DISABLED");
        } else {
          wifiDisableConfirm = true;
          wifiDisableStarted = millis();

          ui.showMessage(
            "PRESS DOWN AGAIN TO DISABLE"
          );
        }
      }

      break;
    }

    case Screen::HISTORY:
      if (direction) {
        ui.subCursor = constrain(
          ui.subCursor + direction,
          0,
          MAX_LOGS - 1
        );
      }

      if (key == Key::BACK) {
        ui.open(Screen::TOOLS);
      }

      if (key == Key::OK) {
        int id = sessionIdAt(ui.subCursor);

        if (id > 0) {
          ui.showMessage(
            "SESSION " + String(id) +
            " - DOWNLOAD IN BROWSER"
          );
        } else {
          ui.showMessage("NO SESSION SELECTED");
        }
      }

      break;

    case Screen::SETTINGS:
    case Screen::DEVICE_INFO:
    case Screen::FIRMWARE:
      handleSettingsKey(key);
      break;
  }
}

// Shift the previewed profile's temperatures by 5 C.
// UP raises, DOWN lowers. The whole profile moves
// together (shape and stage times unchanged), so a bake
// hold changes uniformly and a reflow peak moves with
// the rest of the ramp. Only the preview copy is changed;
// the stored profile is untouched. The shift is rejected
// if any point would leave 0-400 C, or if a reflow peak
// would fall below the alloy liquidus.
int profileCountForMode(Mode mode) {
  int total = 0;

  for (int i = 0; i < profiles.count; i++) {
    if (profiles.items[i].mode == mode) total++;
  }

  return total;
}

bool shiftPreviewProfile(int direction) {
  float delta = -direction * 5.0f;

  if (runtime.active.count == 0 ||
      runtime.active.count > MAX_POINTS) {
    return false;
  }

  for (int i = 0; i < runtime.active.count; i++) {
    float next = runtime.active.points[i].tempC + delta;

    if (next < 0.0f || next > 400.0f) {
      return false;
    }
  }

  if (
    runtime.mode == Mode::REFLOW &&
    runtime.active.peak() + delta < runtime.active.liquidus
  ) {
    return false;
  }

  for (int i = 0; i < runtime.active.count; i++) {
    runtime.active.points[i].tempC += delta;
  }

  return true;
}

// Apply an arrow-key shift and report a limit at most
// once per second so holding the button cannot spam.
void shiftPreview(int direction) {
  if (shiftPreviewProfile(direction)) {
    return;
  }

  uint32_t now = millis();

  if (now - shiftLimitMessageAt < 1000) {
    return;
  }

  shiftLimitMessageAt = now;

  ui.showMessage("TEMPERATURE LIMIT");
}

// Resolve the subCursor-th existing session log, newest
// first, matching the order shown on the history screen.
int sessionIdAt(int index) {
  if (!storage.filesystemReady || index < 0) {
    return -1;
  }

  int found = 0;

  for (uint32_t id = storage.sequence; id > 0; id--) {
    String path = storage.makeLogPath(id);

    if (!LittleFS.exists(path.c_str())) {
      continue;
    }

    if (found == index) {
      return (int)id;
    }

    found++;
  }

  return -1;
}

void handleProcessKey(Key key) {
  int direction =
    key == Key::UP ? -1 :
    key == Key::DOWN ? 1 : 0;

  if (runtime.running()) {
    if (key == Key::BACK) {
      runtime.stop(
        storage,
        RunState::STOPPED,
        &hardware
      );
    }

    return;
  }

  if (runtime.state == RunState::CONFIRM) {
    if (key == Key::BACK) {
      runtime.cancelConfirmation();
    }

    if (key == Key::OK) {
      if (
        runtime.start(
          millis(),
          hardware,
          storage
        )
      ) {
        ui.previewEditing = false;
      } else {
        ui.showMessage("CHECK TEMPERATURE SENSOR");
      }
    }

    return;
  }

  if (
    runtime.state == RunState::COMPLETE ||
    runtime.state == RunState::STOPPED ||
    runtime.state == RunState::FAULT
  ) {
    if (key == Key::OK) {
      ui.previewEditing = false;

      Profile p = runtime.active;

      runtime.preview(
        runtime.mode,
        p,
        runtime.simulated
      );
    }

    if (key == Key::BACK) {
      bool calibration =
        ui.screen == Screen::CHARACTERIZE;

      runtime.reset();

      ui.open(
        calibration
        ? Screen::CALIBRATION
        : Screen::HOME
      );
    }

    return;
  }

  if (ui.previewEditing) {
    if (direction) {
      shiftPreview(direction);
    }

    if (key == Key::OK) {
      if (
        runtime.mode == Mode::REFLOW &&
        ui.selectedProfile < profiles.count
      ) {
        storage.saveProfileIndex(
          ui.selectedProfile
        );
      }

      startProcess();
    }

    if (key == Key::BACK) {
      ui.previewEditing = false;
    }

    return;
  }

  if (key == Key::BACK) {
    bool calibration =
      ui.screen == Screen::CHARACTERIZE;

    bool fromTools =
      ui.screen == Screen::PREHEATER ||
      ui.screen == Screen::DEVICE_TEST ||
      ui.screen == Screen::SIMULATION;

    runtime.reset();

    ui.open(
      calibration
        ? Screen::CALIBRATION
        : fromTools
          ? Screen::TOOLS
          : Screen::HOME
    );

    return;
  }

  if (direction) {
    if (
      runtime.mode == Mode::GRAPH ||
      runtime.mode == Mode::CHARACTERIZE
    ) {
      const int windows[] = {
        60, 120, 300, 600
      };

      int currentIndex = 0;

      for (int i = 0; i < 4; i++) {
        if (runtime.graphWindowS == windows[i]) {
          currentIndex = i;
        }
      }

      currentIndex = constrain(
        currentIndex + direction,
        0,
        3
      );

      runtime.graphWindowS =
        windows[currentIndex];

      return;
    }

    if (runtime.mode == Mode::PREHEATER) {
      ui.preheatTarget = constrain(
        ui.preheatTarget - direction * 5,
        0,
        400
      );

      runtime.active.points[0].tempC =
        ui.preheatTarget;

      runtime.active.points[1].tempC =
        ui.preheatTarget;

      return;
    }

    // With a single profile for this mode (typical for
    // Bake) there is nothing to choose, so UP/DN adjust
    // the target temperature instead.
    if (profileCountForMode(runtime.mode) <= 1) {
      shiftPreview(direction);
      return;
    }

    int next = profiles.next(
      ui.selectedProfile,
      runtime.mode,
      direction
    );

    if (next >= 0) {
      ui.selectedProfile = next;
      ui.previewEditing = false;

      runtime.preview(
        runtime.mode,
        profiles.items[next],
        runtime.simulated
      );

      ui.showMessage(
        profiles.items[next].name
      );
    }
  }

  if (key == Key::OK) {
    if (
      runtime.mode == Mode::REFLOW &&
      ui.selectedProfile < profiles.count
    ) {
      storage.saveProfileIndex(
        ui.selectedProfile
      );
    }

    // When several profiles exist, UP/DN choose between
    // them, so OK enters a second level where UP/DN
    // adjust the target temperature. With one profile
    // (or the preheater) the arrows already adjust, and
    // graph/characterize have no target, so those
    // confirm straight away.
    if (
      runtime.hasTarget() &&
      runtime.mode != Mode::PREHEATER &&
      profileCountForMode(runtime.mode) > 1
    ) {
      ui.previewEditing = true;
      return;
    }

    startProcess();
  }
}

void handleCalibrationKey(Key key) {
  int direction =
    key == Key::UP ? -1 :
    key == Key::DOWN ? 1 : 0;

  if (ui.screen == Screen::OFFSET) {
    if (direction) {
      ui.reference = constrain(
        ui.reference - direction,
        0,
        400
      );
    }

    if (key == Key::OK) {
      if (!hardware.temperature.valid) {
        ui.showMessage("SENSOR INVALID");
        return;
      }

      if (fabsf(hardware.temperature.rate) > 0.3f) {
        ui.showMessage("WAIT FOR STABLE TEMPERATURE");
        return;
      }

      float offset =
        ui.reference -
        hardware.temperature.filtered;

      if (!isfinite(offset) || fabsf(offset) > 50) {
        ui.showMessage("OFFSET OUT OF RANGE");
        return;
      }

      hardware.setCalibration(offset);
      storage.saveOffset(offset);

      ui.showMessage("CALIBRATION SAVED");
    }

    if (key == Key::BACK) {
      ui.open(Screen::CALIBRATION, false);
    }

    return;
  }

  if (direction) {
    ui.subCursor = constrain(
      ui.subCursor + direction,
      0,
      4
    );
  }

  if (key == Key::BACK) {
    ui.open(Screen::TOOLS);
    return;
  }

  if (key != Key::OK) return;

  if (ui.subCursor == 0) {
    ui.reference =
      hardware.temperature.valid
      ? constrain(
          (int)roundf(
            hardware.temperature.calibrated
          ),
          0,
          400
        )
      : 25;

    ui.open(Screen::OFFSET);

    return;
  }

  if (ui.subCursor == 4) {
    char message[48];

    snprintf(
      message,
      sizeof(message),
      "ADC %lu mV   RAW %.1f C",
      (unsigned long)hardware.temperature.adcMv,
      hardware.temperature.raw
    );

    ui.showMessage(message);
    return;
  }

  ui.calibrationTest = ui.subCursor;

  openProcess(
    Screen::CHARACTERIZE,
    Mode::CHARACTERIZE
  );

  if (ui.calibrationTest == 1) {
    strlcpy(
      runtime.active.name,
      "Heating rate",
      sizeof(runtime.active.name)
    );
  }

  if (ui.calibrationTest == 2) {
    strlcpy(
      runtime.active.name,
      "Passive cooling",
      sizeof(runtime.active.name)
    );

    if (hardware.fanPercent[0] != 0) {
      ui.showMessage("SET FAN OFF BEFORE TEST");
    }
  }

  if (ui.calibrationTest == 3) {
    strlcpy(
      runtime.active.name,
      "Fan cooling",
      sizeof(runtime.active.name)
    );

    if (hardware.fanPercent[0] == 0) {
      ui.showMessage("ENABLE FAN BEFORE TEST");
    }
  }
}

void handleSettingsKey(Key key) {
  if (
    ui.screen == Screen::DEVICE_INFO ||
    ui.screen == Screen::FIRMWARE
  ) {
    if (key == Key::BACK) {
      ui.open(Screen::SETTINGS, false);
    }

    return;
  }

  if (ui.resetConfirm) {
    if (key == Key::BACK) {
      ui.resetConfirm = false;
      return;
    }

    if (key == Key::OK) {
      ui.resetConfirm = false;

      hardware.setCalibration(0);
      storage.saveOffset(0);

      ui.showMessage("CALIBRATION RESET");
    }

    return;
  }

  if (ui.formattingConfirm) {
    if (key == Key::BACK) {
      ui.formattingConfirm = false;
      return;
    }

    if (key == Key::OK) {
      ui.formattingConfirm = false;

      if (storage.initializeFilesystem()) {
        profiles.begin();
        storage.saveProfileIndex(0);
        ui.selectedProfile = 0;

        ui.showMessage("STORAGE INITIALIZED");
      } else {
        ui.showMessage("STORAGE ERROR");
      }
    }

    return;
  }

  if (key == Key::UP) {
    ui.subCursor = max(0, ui.subCursor - 1);
  }

  if (key == Key::DOWN) {
    ui.subCursor = min(7, ui.subCursor + 1);
  }

  if (key == Key::BACK) {
    ui.open(Screen::SYSTEM);
    return;
  }

  if (key != Key::OK) return;

  switch (ui.subCursor) {
    case 0: {
      uint8_t next = (ui.themeIndex + 1) % 5;
      ui.setTheme(next);
      storage.saveTheme(next);
      ui.showMessage(String("THEME: ") + Interface::themeName(next));
      break;
    }

    case 1: {
      uint8_t next = ui.brightness >= 100 ? 25 : ui.brightness + 25;
      ui.setBrightness(next);
      storage.setBrightness(next);
      ui.dirty = true;
      break;
    }

    case 2: {
      bool next = !ui.showHints;
      ui.showHints = next;
      storage.setShowHints(next);
      ui.dirty = true;
      break;
    }

    case 3: {
      uint8_t next = (ui.langIndex + 1) % LANG_COUNT;
      ui.setLang(next);
      storage.setLang(next);
      ui.showMessage(String("LANG: ") + langCode(next));
      break;
    }

    case 4:
      ui.open(Screen::DEVICE_INFO);
      break;

    case 5:
      hardware.stockRelease();
      ui.open(Screen::FIRMWARE);
      break;

    case 6:
      ui.formattingConfirm = true;
      break;

    case 7:
      ui.resetConfirm = true;
      break;
  }
}