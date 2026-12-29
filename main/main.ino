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

TaskHandle_t webTaskHandle = nullptr;

void webTask(void*) {
  for (;;) {
    web.update();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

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
  hardware.setStockMin(storage.stockMin);

  hardware.estimatedSetpoint =
    max(storage.savedSetpoint, storage.stockMin);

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

  ui.setTheme(storage.themeIndex);
  ui.showHints = storage.showHints;
  ui.postRunCoolTo60 = storage.postRunCoolTo60;
  runtime.postRunCoolEnabled = storage.postRunCoolTo60;
  displayReady = ui.begin();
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

  // Run the HTTP server and Wi-Fi portal on Core 0 so file
  // downloads and OTA uploads never block the display, buttons,
  // sensor sampling, or stock controller pulses on Core 1.
  xTaskCreatePinnedToCore(
    webTask,
    "web",
    8192,
    nullptr,
    1,
    &webTaskHandle,
    0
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
    hardware.updateFan(now);

    // Keep the web dashboard's reading live even
    // without a display.
    if (now - lastSensor >= SENSOR_INTERVAL_MS) {
      lastSensor = now;
      hardware.sampleTemperature(now);
    }

    delay(50);

    return;
  }

  hardware.updateStock(now);
  hardware.updateFan(now);

  Key key = hardware.readButtons(now);

  if (hardware.stockBusy) {
    // Keep timing-sensitive HIGH button pulses uninterrupted,
    // while still handling BACK, sensor faults, and throttled
    // display updates during LOW gaps.
    if (key == Key::BACK) {
      if (runtime.running()) {
        runtime.stop(
          storage,
          RunState::STOPPED,
          &hardware
        );

        ui.sendingStock = false;
        ui.showMessage("SESSION STOPPED");
      } else if (ui.sendingStock) {
        hardware.cancelStock();

        ui.sendingStock = false;

        ui.showMessage("CANCELLED - VERIFY STOCK SET");
      } else {
        // Automated post-run cooldown move: finish cleanly with ENT
        // so setpoint sync is preserved, and warn that plate may be hot.
        hardware.finishStockEarly();
        ui.showMessage("HEATER MOVE STOPPED - MAY BE HOT");
      }
    }

    if (now - lastSensor >= SENSOR_INTERVAL_MS) {
      lastSensor = now;
      hardware.sampleTemperature(now);
      runtime.update(now, hardware, storage);
    }

    if (
      hardware.isStockPulseIdle() &&
      now - lastRender >= 500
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

    return;
  }

  if (hardware.stockCompleted) {
    hardware.stockCompleted = false;

    bool wasManualSend = ui.sendingStock;
    ui.sendingStock = false;

    // Avoid NVS flash wear and toast spam on every automated
    // PID step; persist setpoint once when idle/session ends.
    if (!runtime.running()) {
      storage.saveSetpoint(
        hardware.estimatedSetpoint
      );

      if (wasManualSend) {
        ui.showMessage("SETPOINT UPDATED");
      }
    }
  }

  if (now - lastSensor >= SENSOR_INTERVAL_MS) {
    lastSensor = now;
    hardware.sampleTemperature(now);
  }

  runtime.update(now, hardware, storage);
  runtime.updatePostRun(hardware);

  if (key != Key::NONE) {
    handleKey(key);
    ui.dirty = true;
  }

  if (hardware.stockBusy) return;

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
    ProfileManager::Lock lock(profiles.mutex);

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
          ui.reference = max(
            (int)hardware.estimatedSetpoint,
            (int)hardware.stockMinSetpoint
          );

          ui.returnScreen = Screen::HOME;
          ui.open(Screen::STOCK_SYNC);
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
        ui.subCursor = (ui.subCursor + direction + 7) % 7;
      }

      if (key == Key::BACK) {
        ui.open(Screen::HOME);
        break;
      }

      if (key != Key::OK) break;

      switch (ui.subCursor) {
        case 0:
          ui.manualTarget =
            hardware.estimatedSetpoint;

          ui.open(Screen::MANUAL);
          break;

        case 1:
          openProcess(
            Screen::PREHEATER,
            Mode::PREHEATER
          );
          break;

        case 2:
          ui.returnScreen = Screen::TOOLS;
          openProcess(
            Screen::DEVICE_TEST,
            Mode::DEVICE_TEST
          );
          break;

        case 3:
          openProcess(
            Screen::SIMULATION,
            Mode::REFLOW,
            true
          );
          break;

        case 4:
          ui.open(Screen::FAN);
          break;

        case 5:
          ui.open(Screen::CALIBRATION);
          break;

        case 6:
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
        ui.open(Screen::TOOLS);
        break;
      }

      if (!hardware.stockKnown) {
        if (key == Key::OK) {
          ui.reference =
            hardware.estimatedSetpoint;

          ui.returnScreen = Screen::MANUAL;
          ui.open(Screen::STOCK_SYNC);
        }

        break;
      }

      if (direction) {
        ui.manualTarget = constrain(
          ui.manualTarget - direction * 5,
          (int)hardware.stockMinSetpoint,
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
          (int)hardware.stockMinSetpoint,
          STOCK_MAX
        );
      }

      if (key == Key::OK) {
        hardware.synchronizeStock(ui.reference);

        storage.saveSetpoint(ui.reference);

        ui.manualTarget = ui.reference;
        ui.calibrationDoneMask |= (1 << 1);

        if (ui.returnScreen == Screen::CALIBRATION) {
          ui.open(Screen::CALIBRATION, false);
          ui.subCursor = 2;
          ui.calibrationStep = 2;
        } else if (ui.returnScreen == Screen::HOME) {
          ui.open(Screen::HOME);
        } else {
          ui.open(Screen::MANUAL);
        }

        ui.showMessage("SETPOINT CONFIRMED");
      }

      if (key == Key::BACK) {
        if (ui.returnScreen == Screen::CALIBRATION) {
          ui.open(Screen::CALIBRATION, false);
          ui.subCursor = ui.calibrationStep;
        } else if (ui.returnScreen == Screen::HOME) {
          ui.open(Screen::HOME);
        } else {
          ui.open(Screen::MANUAL);
        }
      }

      break;
    }

    case Screen::STOCK_MIN: {
      if (direction) {
        ui.stockMinEdit = constrain(
          ui.stockMinEdit - direction * 5,
          STOCK_MIN,
          STOCK_MAX_MIN_LIMIT
        );
      }

      if (key == Key::OK) {
        hardware.setStockMin(ui.stockMinEdit);
        storage.saveStockMin(ui.stockMinEdit);

        if (ui.manualTarget < hardware.stockMinSetpoint) {
          ui.manualTarget = hardware.stockMinSetpoint;
        }

        ui.calibrationDoneMask |= (1 << 0);
        ui.open(Screen::CALIBRATION, false);
        ui.subCursor = 1;
        ui.calibrationStep = 1;
        ui.showMessage("STOCK MIN SAVED");
      }

      if (key == Key::BACK) {
        ui.open(Screen::CALIBRATION, false);
        ui.subCursor = ui.calibrationStep;
      }

      break;
    }

    case Screen::CALIBRATION:
    case Screen::OFFSET:
      handleCalibrationKey(key);
      break;

    case Screen::FAN: {
      if (FAN_PWM_VALIDATED) {
        if (key == Key::UP) {
          runtime.postRunCooling = false;
          uint8_t next = min(100, (int)hardware.fanPercent[0] + 10);
          hardware.setFan(0, next);
        }

        if (key == Key::DOWN) {
          runtime.postRunCooling = false;
          uint8_t next = max(0, (int)hardware.fanPercent[0] - 10);
          hardware.setFan(0, next);
        }

        if (key == Key::OK) {
          runtime.postRunCooling = false;
          hardware.setFan(0, hardware.fanPercent[0] > 0 ? 0 : 100);
        }
      } else {
        if (key == Key::UP) {
          runtime.postRunCooling = false;
          hardware.setFan(0, 100);
        }

        if (key == Key::DOWN) {
          runtime.postRunCooling = false;
          hardware.setFan(0, 0);
        }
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
  ProfileManager::Lock lock(profiles.mutex);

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

  runtime.hasOriginalProfile = true;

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
  uint32_t seq = storage.getSequence();

  for (uint32_t id = seq; id > 0; id--) {
    String path = storage.makeLogPath(id);

    if (!storage.exists(path.c_str())) {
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
      bool fromCalibration =
        ui.screen == Screen::CHARACTERIZE ||
        (ui.screen == Screen::DEVICE_TEST &&
         ui.returnScreen == Screen::CALIBRATION);

      if (fromCalibration) {
        if (ui.screen == Screen::CHARACTERIZE) {
          if (ui.calibrationTest == 1) ui.calibrationDoneMask |= (1 << 4);
          if (ui.calibrationTest == 2) ui.calibrationDoneMask |= (1 << 5);
          if (ui.calibrationTest == 3) ui.calibrationDoneMask |= (1 << 6);
        } else if (ui.screen == Screen::DEVICE_TEST) {
          ui.calibrationDoneMask |= (1 << 7);
        }
      }

      runtime.reset();

      if (fromCalibration) {
        ui.open(Screen::CALIBRATION, false);
        ui.subCursor = min(7, ui.calibrationStep + 1);
        ui.calibrationStep = ui.subCursor;
      } else {
        ui.open(Screen::HOME);
      }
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
    bool fromCalibration =
      ui.screen == Screen::CHARACTERIZE ||
      (ui.screen == Screen::DEVICE_TEST &&
       ui.returnScreen == Screen::CALIBRATION);

    bool fromTools =
      ui.screen == Screen::PREHEATER ||
      ui.screen == Screen::DEVICE_TEST ||
      ui.screen == Screen::SIMULATION;

    runtime.reset();

    if (fromCalibration) {
      ui.open(Screen::CALIBRATION, false);
      ui.subCursor = ui.calibrationStep;
    } else {
      ui.open(
        fromTools
          ? Screen::TOOLS
          : Screen::HOME
      );
    }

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

    int next = -1;
    Profile nextProfile;

    {
      ProfileManager::Lock lock(profiles.mutex);
      next = profiles.next(
        ui.selectedProfile,
        runtime.mode,
        direction
      );

      if (next >= 0) {
        nextProfile = profiles.items[next];
      }
    }

    if (next >= 0) {
      ui.selectedProfile = next;
      ui.previewEditing = false;

      runtime.preview(
        runtime.mode,
        nextProfile,
        runtime.simulated
      );

      ui.showMessage(
        nextProfile.name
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
      ui.calibrationDoneMask |= (1 << 3);

      ui.open(Screen::CALIBRATION, false);
      ui.subCursor = 4;
      ui.calibrationStep = 4;
      ui.showMessage("CALIBRATION SAVED");
    }

    if (key == Key::BACK) {
      ui.open(Screen::CALIBRATION, false);
      ui.subCursor = ui.calibrationStep;
    }

    return;
  }

  if (direction) {
    ui.subCursor = constrain(
      ui.subCursor + direction,
      0,
      7
    );
    ui.calibrationStep = ui.subCursor;
  }

  if (key == Key::BACK) {
    ui.open(Screen::TOOLS);
    return;
  }

  if (key != Key::OK) return;

  ui.calibrationStep = ui.subCursor;

  switch (ui.subCursor) {
    case 0:
      ui.stockMinEdit = hardware.stockMinSetpoint;
      ui.open(Screen::STOCK_MIN);
      return;

    case 1:
      ui.reference = max(
        (int)hardware.estimatedSetpoint,
        (int)hardware.stockMinSetpoint
      );
      ui.returnScreen = Screen::CALIBRATION;
      ui.open(Screen::STOCK_SYNC);
      return;

    case 2: {
      char message[48];

      snprintf(
        message,
        sizeof(message),
        "ADC %lu mV   RAW %.1f C",
        (unsigned long)hardware.temperature.adcMv,
        hardware.temperature.raw
      );

      if (hardware.temperature.valid) {
        ui.calibrationDoneMask |= (1 << 2);
      }

      ui.showMessage(message, 3000);
      return;
    }

    case 3:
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

    case 4:
      ui.calibrationTest = 1;
      openProcess(
        Screen::CHARACTERIZE,
        Mode::CHARACTERIZE
      );
      strlcpy(
        runtime.active.name,
        "Heating rate",
        sizeof(runtime.active.name)
      );
      return;

    case 5:
      runtime.postRunCooling = false;
      hardware.setFan(0, 0);
      ui.calibrationTest = 2;
      openProcess(
        Screen::CHARACTERIZE,
        Mode::CHARACTERIZE
      );
      strlcpy(
        runtime.active.name,
        "Passive cooling",
        sizeof(runtime.active.name)
      );
      ui.showMessage("FAN SET OFF - READY");
      return;

    case 6:
      runtime.postRunCooling = false;
      hardware.setFan(0, 100);
      ui.calibrationTest = 3;
      openProcess(
        Screen::CHARACTERIZE,
        Mode::CHARACTERIZE
      );
      strlcpy(
        runtime.active.name,
        "Fan cooling",
        sizeof(runtime.active.name)
      );
      ui.showMessage("FAN SET 100% - READY");
      return;

    case 7:
      ui.returnScreen = Screen::CALIBRATION;
      openProcess(
        Screen::DEVICE_TEST,
        Mode::DEVICE_TEST
      );
      return;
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
    ui.subCursor = min(8, ui.subCursor + 1);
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

    case 4: {
      bool next = !ui.postRunCoolTo60;
      ui.postRunCoolTo60 = next;
      runtime.postRunCoolEnabled = next;
      storage.setPostRunCoolTo60(next);
      ui.dirty = true;
      ui.showMessage(next ? "FAN: COOL TO <60C" : "FAN: STOP AFTER RUN");
      break;
    }

    case 5:
      ui.open(Screen::DEVICE_INFO);
      break;

    case 6:
      hardware.stockRelease();
      ui.open(Screen::FIRMWARE);
      break;

    case 7:
      ui.formattingConfirm = true;
      break;

    case 8:
      ui.resetConfirm = true;
      break;
  }
}