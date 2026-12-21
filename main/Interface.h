#pragma once

#include "Config.h"
#include "Hardware.h"
#include "Profiles.h"
#include "Storage.h"
#include "Runtime.h"

#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>

#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>

#include <esp_heap_caps.h>
#include <new>

// ============================================================
// LYRION REFLOW
// Display interface
// ESP32-S3 / ST7789 / 320 x 240
// ============================================================

class Interface {
public:

  // ----------------------------------------------------------
  // Interface state
  // ----------------------------------------------------------

  Screen screen = Screen::HOME;

  int cursor = 0;
  int scroll = 0;
  int subCursor = 0;

  int selectedProfile = 0;

  int manualTarget = 100;
  int preheatTarget = 100;

  float reference = 25.0f;

  int calibrationTest = 0;

  bool dirty = true;

  bool manualConfirm = false;
  bool formattingConfirm = false;
  bool resetConfirm = false;

  bool sendingStock = false;

  // In a process preview, OK enters temperature-adjust mode:
  // UP/DN then shifts the previewed profile instead of
  // cycling profiles. BACK returns to profile selection.
  bool previewEditing = false;

  bool portalActive = false;


  String setupPassword;

  // ----------------------------------------------------------
  // Display initialization
  // ----------------------------------------------------------

  bool begin() {

    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, LOW);

    SPI.begin(
      TFT_SCK,
      -1,
      TFT_MOSI,
      TFT_CS
    );

    display.init(240, 320);
    display.setRotation(TFT_ROTATION);

    display.setSPISpeed(40000000);

    display.fillScreen(BG);

    canvas = new (std::nothrow) GFXcanvas16(
      WIDTH,
      HEIGHT
    );

    if (!canvas || !canvas->getBuffer()) {

      display.fillScreen(BG);

      display.setTextColor(RED);
      display.setTextSize(2);
      display.setCursor(12, 90);
      display.print("Display memory error");

      digitalWrite(TFT_BL, HIGH);

      return false;
    }

    canvas->setTextWrap(false);

    previousFrame = (uint16_t*)heap_caps_malloc(
      WIDTH * HEIGHT * sizeof(uint16_t),
      MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT
    );

    if (previousFrame) {
      memset(
        previousFrame,
        0xFF,
        WIDTH * HEIGHT * sizeof(uint16_t)
      );
    }

    digitalWrite(TFT_BL, HIGH);

    drawBoot();

    dirty = true;

    return true;
  }

  // ----------------------------------------------------------
  // Navigation
  // ----------------------------------------------------------

  void open(Screen next, bool resetSubCursor = true) {

    screen = next;

    if (resetSubCursor) {
      subCursor = 0;
    }

    manualConfirm = false;
    formattingConfirm = false;
    resetConfirm = false;
    previewEditing = false;

    sendingStock = false;

    messageUntil = 0;

    dirty = true;
  }

  void moveHome(int direction) {

    cursor += direction;

    if (cursor < 0) {
      cursor = MENU_COUNT - 1;
    }

    if (cursor >= MENU_COUNT) {
      cursor = 0;
    }

    if (cursor < scroll) {
      scroll = cursor;
    }

    if (cursor >= scroll + VISIBLE_ROWS) {
      scroll = cursor - VISIBLE_ROWS + 1;
    }

    dirty = true;
  }

  void showMessage(
    const String &text,
    uint32_t duration = 2000
  ) {

    message = text;
    messageUntil = millis() + duration;

    dirty = true;
  }

  // ----------------------------------------------------------
  // Main rendering
  // ----------------------------------------------------------

  void render(
    Hardware &hw,
    Runtime &rt,
    ProfileManager &profiles,
    Storage &storage
  ) {

    if (!canvas) return;

    canvas->fillScreen(BG);

    switch (screen) {

      case Screen::HOME:
        drawHome(hw);
        break;

      case Screen::REFLOW:
      case Screen::BAKE:
      case Screen::DEVICE_TEST:
      case Screen::PREHEATER:
      case Screen::GRAPH:
      case Screen::SIMULATION:
      case Screen::CHARACTERIZE:
        drawProcess(hw, rt, profiles, storage);
        break;

      case Screen::MANUAL:
        drawManual(hw);
        break;

      case Screen::STOCK_SYNC:
        drawStockSync(hw);
        break;

      case Screen::CALIBRATION:
        drawCalibrationMenu(hw);
        break;

      case Screen::OFFSET:
        drawOffset(hw);
        break;

      case Screen::HISTORY:
        drawHistory(storage);
        break;

      case Screen::FAN:
        drawFan(hw);
        break;

      case Screen::WIFI:
        drawWifi();
        break;

      case Screen::SETTINGS:
        drawSettings();
        break;

      case Screen::DEVICE_INFO:
        drawDeviceInfo(storage, profiles);
        break;

      case Screen::FIRMWARE:
        drawFirmware();
        break;

      default:
        drawHome(hw);
        break;
    }

    if (
      messageUntil != 0 &&
      (int32_t)(messageUntil - millis()) > 0
    ) {
      drawMessage();
    } else {
      messageUntil = 0;
    }

    flush();

    dirty = false;
  }

private:

  // ==========================================================
  // Display configuration
  // ==========================================================

  static constexpr int WIDTH = 320;
  static constexpr int HEIGHT = 240;

  static constexpr int MENU_COUNT = 12;
  static constexpr int VISIBLE_ROWS = 6;

  Adafruit_ST7789 display =
    Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);

  GFXcanvas16 *canvas = nullptr;

  uint16_t *previousFrame = nullptr;

  String message;

  uint32_t messageUntil = 0;

  // ==========================================================
  // Industrial dark theme - aliases to shared palette
  // ==========================================================

  static constexpr uint16_t BG       = Theme::BG;
  static constexpr uint16_t PANEL    = Theme::PANEL;
  static constexpr uint16_t HEADER   = Theme::HEADER;
  static constexpr uint16_t SELECTED = Theme::SELECTED;

  static constexpr uint16_t GREEN    = Theme::GREEN;
  static constexpr uint16_t WHITE    = Theme::WHITE;
  static constexpr uint16_t MUTED    = Theme::MUTED;
  static constexpr uint16_t DIM      = Theme::DIM;

  static constexpr uint16_t PURPLE   = Theme::PURPLE;
  static constexpr uint16_t BLUE     = Theme::BLUE;
  static constexpr uint16_t AMBER    = Theme::AMBER;
  static constexpr uint16_t RED      = Theme::RED;

  static constexpr uint16_t BORDER   = Theme::BORDER;
  static constexpr uint16_t GRID     = Theme::GRID;
  static constexpr uint16_t HOT_ZONE = Theme::HOT_ZONE;

  // ==========================================================
  // Display refresh
  // ==========================================================

  void flush() {

    uint16_t *buffer = canvas->getBuffer();

    if (!buffer) return;

    if (!previousFrame) {

      display.drawRGBBitmap(
        0,
        0,
        buffer,
        WIDTH,
        HEIGHT
      );

      return;
    }

    int firstChanged = -1;

    const size_t rowBytes =
      WIDTH * sizeof(uint16_t);

    for (int y = 0; y <= HEIGHT; y++) {

      bool changed = false;

      if (y < HEIGHT) {

        int offset = y * WIDTH;

        changed = memcmp(
          buffer + offset,
          previousFrame + offset,
          rowBytes
        ) != 0;
      }

      if (changed && firstChanged < 0) {

        firstChanged = y;
      }

      if (!changed && firstChanged >= 0) {

        int rows = y - firstChanged;

        int offset = firstChanged * WIDTH;

        display.drawRGBBitmap(
          0,
          firstChanged,
          buffer + offset,
          WIDTH,
          rows
        );

        memcpy(
          previousFrame + offset,
          buffer + offset,
          rows * rowBytes
        );

        firstChanged = -1;
      }
    }
  }

  // ==========================================================
  // Text helpers
  // ==========================================================

  void text(
    const String &value,
    int x,
    int y,
    uint16_t color = WHITE,
    int size = 1
  ) {

    canvas->setFont(nullptr);
    canvas->setTextSize(size);
    canvas->setTextColor(color);
    canvas->setCursor(x, y);

    canvas->print(value);
  }

  void centered(
    const String &value,
    int x,
    int y,
    uint16_t color = WHITE,
    int size = 1
  ) {

    int width = value.length() * 6 * size;

    text(
      value,
      x - width / 2,
      y,
      color,
      size
    );
  }

  void rightText(
    const String &value,
    int x,
    int y,
    uint16_t color = WHITE,
    int size = 1
  ) {

    int width = value.length() * 6 * size;

    text(
      value,
      x - width,
      y,
      color,
      size
    );
  }

  void fontText(
    const String &value,
    int x,
    int baseline,
    uint16_t color = WHITE,
    const GFXfont *font = &FreeSans9pt7b
  ) {

    canvas->setFont(font);
    canvas->setTextSize(1);

    canvas->setTextColor(color);
    canvas->setCursor(x, baseline);

    canvas->print(value);

    canvas->setFont(nullptr);
  }

  void fontCentered(
    const String &value,
    int center,
    int baseline,
    uint16_t color = WHITE,
    const GFXfont *font = &FreeSans9pt7b
  ) {

    canvas->setFont(font);
    canvas->setTextSize(1);

    int16_t x1;
    int16_t y1;

    uint16_t w;
    uint16_t h;

    canvas->getTextBounds(
      value.c_str(),
      0,
      0,
      &x1,
      &y1,
      &w,
      &h
    );

    canvas->setCursor(
      center - (int)w / 2 - x1,
      baseline
    );

    canvas->setTextColor(color);

    canvas->print(value);

    canvas->setFont(nullptr);
  }

  String utf8Prefix(
    const String &value,
    unsigned int length
  ) {

    if (length >= value.length()) {
      return value;
    }

    unsigned int end = length;

    while (
      end > 0 &&
      ((uint8_t)value[end] & 0xC0) == 0x80
    ) {
      end--;
    }

    return value.substring(0, end);
  }

  String shorten(
    const String &value,
    unsigned int length
  ) {

    if (value.length() <= length) {
      return value;
    }

    if (length < 4) {
      return utf8Prefix(value, length);
    }

    return utf8Prefix(value, length - 3) + "...";
  }

  String tempString(float value) {

    if (!isfinite(value)) {
      return "--.-";
    }

    return String(value, 1);
  }

  String rateString(float value) {

    if (!isfinite(value)) {
      return "--";
    }

    String result;

    if (value > 0) {
      result = "+";
    }

    result += String(value, 2);

    return result;
  }

  String clockString(uint32_t seconds) {

    char buffer[20];

    uint32_t hours = seconds / 3600;
    uint32_t minutes = (seconds / 60) % 60;
    uint32_t secs = seconds % 60;

    if (hours > 0) {

      snprintf(
        buffer,
        sizeof(buffer),
        "%lu:%02lu:%02lu",
        (unsigned long)hours,
        (unsigned long)minutes,
        (unsigned long)secs
      );

    } else {

      snprintf(
        buffer,
        sizeof(buffer),
        "%02lu:%02lu",
        (unsigned long)minutes,
        (unsigned long)secs
      );
    }

    return String(buffer);
  }

  // ==========================================================
  // Common interface components
  // ==========================================================

  void drawHeader(
    const String &title,
    const String &status = "",
    uint16_t statusColor = GREEN
  ) {

    canvas->fillRect(0, 0, WIDTH, 25, HEADER);

    canvas->fillRect(0, 0, 3, 25, GREEN);

    fontText(
      shorten(title, 19),
      10,
      18,
      WHITE,
      &FreeSansBold9pt7b
    );

    if (status.length()) {

      rightText(
        shorten(status, 17),
        311,
        9,
        statusColor
      );
    }

    canvas->drawFastHLine(
      0,
      24,
      WIDTH,
      BORDER
    );
  }

  void drawFooter(
    const String &left,
    const String &middle,
    const String &right
  ) {

    canvas->fillRect(
      0,
      218,
      WIDTH,
      22,
      HEADER
    );

    canvas->drawFastHLine(
      0,
      218,
      WIDTH,
      BORDER
    );

    text(left, 7, 226, MUTED);

    centered(
      middle,
      160,
      226,
      GREEN
    );

    rightText(
      right,
      313,
      226,
      MUTED
    );
  }

  bool isProcessScreen() const {

    switch (screen) {

      case Screen::REFLOW:
      case Screen::BAKE:
      case Screen::DEVICE_TEST:
      case Screen::PREHEATER:
      case Screen::GRAPH:
      case Screen::SIMULATION:
      case Screen::CHARACTERIZE:
        return true;

      default:
        return false;
    }
  }

  void drawMessage() {

    int y = isProcessScreen() ? 148 : 190;

    canvas->fillRoundRect(
      5,
      y,
      310,
      25,
      4,
      SELECTED
    );

    canvas->drawRoundRect(
      5,
      y,
      310,
      25,
      4,
      GREEN
    );

    centered(
      shorten(message, 48),
      160,
      y + 9,
      WHITE
    );
  }

  void drawCard(
    int x,
    int y,
    int w,
    int h
  ) {

    canvas->fillRoundRect(
      x,
      y,
      w,
      h,
      5,
      PANEL
    );

    canvas->drawRoundRect(
      x,
      y,
      w,
      h,
      5,
      BORDER
    );
  }

  void drawRow(
    const String &label,
    int y,
    bool selected,
    const String &value = ""
  ) {

    if (selected) {

      canvas->fillRoundRect(
        5,
        y,
        310,
        22,
        3,
        SELECTED
      );

      canvas->fillRect(
        5,
        y + 2,
        3,
        18,
        GREEN
      );
    }

    fontText(
      label,
      15,
      y + 16,
      selected ? WHITE : MUTED
    );

    if (value.length()) {

      rightText(
        value,
        304,
        y + 7,
        selected ? GREEN : MUTED
      );

    } else {

      rightText(
        ">",
        304,
        y + 7,
        selected ? GREEN : DIM
      );
    }
  }

  void drawValueRow(
    const String &label,
    const String &value,
    int y,
    uint16_t color = WHITE
  ) {

    text(label, 13, y, MUTED);

    rightText(value, 306, y, color);
  }

  // ==========================================================
  // Boot screen
  // ==========================================================

  void drawBoot() {

    canvas->fillScreen(BG);

    canvas->fillRoundRect(
      134,
      45,
      52,
      52,
      10,
      SELECTED
    );

    canvas->fillRect(
      148,
      56,
      6,
      29,
      GREEN
    );

    canvas->fillRect(
      148,
      79,
      24,
      6,
      GREEN
    );

    fontCentered(
      "LYRION",
      160,
      136,
      WHITE,
      &FreeSansBold12pt7b
    );

    centered(
      "REFLOW CONTROL SYSTEM",
      160,
      151,
      GREEN
    );

    centered(
      LYRION_VERSION,
      160,
      189,
      MUTED
    );

    canvas->fillRoundRect(
      60,
      211,
      200,
      3,
      1,
      GREEN
    );

    flush();

    delay(450);
  }

  // ==========================================================
  // Main menu
  // ==========================================================

  void drawHome(Hardware &hw) {

    static const char *const labels[] = {

      "Reflow",
      "Bake",
      "Device Test",
      "Manual",
      "Preheater",
      "Live Graph",
      "Simulation",
      "Calibration",
      "History",
      "Fan Control",
      "Setup WiFi",
      "Settings"
    };

    bool connected =
      WiFi.status() == WL_CONNECTED;

    drawHeader(
      "Reflow control",
      connected
        ? "WIFI ONLINE"
        : WiFi.getMode() == WIFI_OFF
          ? "WIFI OFF"
          : "OFFLINE",
      connected ? GREEN : MUTED
    );

    // Temperature strip

    canvas->fillRect(
      0,
      25,
      WIDTH,
      49,
      PANEL
    );

    text(
      hw.temperature.valid
        ? "PLATE TEMP"
        : "SENSOR FAULT",
      10,
      31,
      hw.temperature.valid ? MUTED : RED
    );

    String temperature = hw.temperature.valid
      ? tempString(hw.temperature.calibrated)
      : "--.-";

    fontText(
      temperature,
      9,
      65,
      hw.temperature.valid ? GREEN : RED,
      &FreeSansBold12pt7b
    );

    text("C", 98, 53, MUTED);

    canvas->drawFastVLine(
      116,
      32,
      33,
      BORDER
    );

    text("RATE C/s", 129, 31, MUTED);

    text(
      hw.temperature.valid
        ? rateString(hw.temperature.rate)
        : "--",
      129,
      51,
      WHITE,
      2
    );

    canvas->drawFastVLine(
      229,
      32,
      33,
      BORDER
    );

    text("FAN", 243, 31, MUTED);

    text(
      hw.fanPercent[0] > 0 ? "ON" : "OFF",
      243,
      51,
      hw.fanPercent[0] > 0 ? GREEN : MUTED,
      2
    );

    // Main menu

    cursor = constrain(cursor, 0, MENU_COUNT - 1);

    scroll = constrain(
      scroll,
      0,
      MENU_COUNT - VISIBLE_ROWS
    );

    for (int row = 0; row < VISIBLE_ROWS; row++) {

      int index = scroll + row;

      if (index >= MENU_COUNT) break;

      String value;

      if (index == 9) {

        value = hw.fanPercent[0] > 0
          ? "ON"
          : "OFF";
      }

      if (index == 10 && connected) {

        value = WiFi.localIP().toString();
      }

      drawRow(
        labels[index],
        77 + row * 23,
        cursor == index,
        value
      );
    }

    // Scroll position

    canvas->fillRect(
      317,
      78,
      2,
      136,
      BORDER
    );

    int thumbHeight =
      136 * VISIBLE_ROWS / MENU_COUNT;

    int thumbY =
      78 + (136 - thumbHeight) *
      scroll / (MENU_COUNT - VISIBLE_ROWS);

    canvas->fillRect(
      317,
      thumbY,
      2,
      thumbHeight,
      GREEN
    );

    drawFooter(
      "UP/DN NAV",
      "OK SELECT",
      String(cursor + 1) + "/" + String(MENU_COUNT)
    );
  }

  // ==========================================================
  // Graph helpers
  // ==========================================================

  int graphX(
    float seconds,
    float start,
    float end
  ) {

    if (end <= start) return 31;

    float position =
      (seconds - start) / (end - start);

    position = constrain(
      position,
      0.0f,
      1.0f
    );

    return 31 + (int)(position * 278.0f);
  }

  int graphY(
    float temperature,
    float maximum
  ) {

    if (!isfinite(temperature)) return 176;

    maximum = max(1.0f, maximum);

    float position = constrain(
      temperature / maximum,
      0.0f,
      1.0f
    );

    return 176 - (int)(position * 108.0f);
  }

  void dashedHorizontal(
    int y,
    uint16_t color
  ) {

    for (int x = 31; x < 309; x += 7) {

      canvas->drawFastHLine(
        x,
        y,
        3,
        color
      );
    }
  }

  void dashedVertical(
    int x,
    uint16_t color
  ) {

    for (int y = 68; y < 176; y += 6) {

      canvas->drawFastVLine(
        x,
        y,
        3,
        color
      );
    }
  }

  void drawGraph(
    Hardware &hw,
    Runtime &rt
  ) {

    bool continuous = !rt.hasTarget();

    float elapsed =
      rt.elapsedMs / 1000.0f;

    float duration =
      max(1.0f, (float)rt.durationS());

    float start = 0;

    float end = duration;

    if (continuous && elapsed > duration) {

      start = elapsed - duration;
      end = elapsed;
    }

    // Temperature axis

    float peak = 0.0f;

    if (continuous) {

      // Auto-scale from the visible window of recorded data.

      for (int i = 0; i < rt.sampleCount; i++) {

        const GraphSample &sample = rt.samples[i];

        float seconds =
          sample.elapsedMs / 1000.0f;

        if (seconds < start || seconds > end) continue;

        if (isfinite(sample.actual)) {
          peak = max(peak, sample.actual);
        }

        if (isfinite(sample.target)) {
          peak = max(peak, sample.target);
        }
      }
    } else {

      // Keep the scale stable while running: the profile
      // peak defines the axis, not the growing live maximum.

      peak = rt.active.peak();
    }

    for (int i = 0; i < rt.active.count; i++) {

      float point = rt.active.points[i].tempC;

      if (isfinite(point)) {
        peak = max(peak, point);
      }
    }

    float top = ceilf(
      (peak + 25.0f) / 25.0f
    ) * 25.0f;

    top = max(50.0f, top);

    // Plot area

    canvas->fillRect(
      31,
      68,
      279,
      109,
      PANEL
    );

    // Reflow region

    if (
      rt.mode == Mode::REFLOW &&
      rt.hasTarget() &&
      rt.active.liquidus > 0 &&
      rt.active.liquidus < top
    ) {

      int liquidusY = graphY(
        rt.active.liquidus,
        top
      );

      canvas->fillRect(
        31,
        68,
        279,
        liquidusY - 68,
        HOT_ZONE
      );
    }

    // Horizontal grid

    for (int i = 0; i <= 4; i++) {

      float temp = top * i / 4.0f;

      int y = graphY(temp, top);

      canvas->drawFastHLine(
        31,
        y,
        279,
        GRID
      );

      rightText(
        String((int)roundf(temp)),
        27,
        y - 3,
        MUTED
      );
    }

    // Vertical grid

    for (int i = 0; i <= 4; i++) {

      int x = 31 + i * 278 / 4;

      canvas->drawFastVLine(
        x,
        68,
        109,
        GRID
      );
    }

    // Liquidus and stage lines

    if (
      rt.mode == Mode::REFLOW &&
      rt.hasTarget()
    ) {

      if (
        rt.active.liquidus > 0 &&
        rt.active.liquidus < top
      ) {

        int y = graphY(
          rt.active.liquidus,
          top
        );

        dashedHorizontal(y, AMBER);
      }

      uint32_t boundaries[] = {

        rt.active.preheatEnd,
        rt.active.soakEnd,
        rt.active.reflowEnd
      };

      for (int i = 0; i < 3; i++) {

        float seconds =
          boundaries[i] *
          rt.timeScale / 100.0f;

        if (seconds > start && seconds < end) {

          dashedVertical(
            graphX(seconds, start, end),
            DIM
          );
        }
      }
    }

    // Target curve

    if (
      rt.hasTarget() &&
      rt.active.count >= 2
    ) {

      for (int i = 1; i < rt.active.count; i++) {

        const ProfilePoint &a =
          rt.active.points[i - 1];

        const ProfilePoint &b =
          rt.active.points[i];

        float timeA =
          a.timeS * rt.timeScale / 100.0f;

        float timeB =
          b.timeS * rt.timeScale / 100.0f;

        int x1 = graphX(timeA, start, end);
        int x2 = graphX(timeB, start, end);

        int y1 = graphY(a.tempC, top);
        int y2 = graphY(b.tempC, top);

        if (rt.mode == Mode::REFLOW) {

          canvas->drawLine(
            x1, y1,
            x2, y2,
            PURPLE
          );

          canvas->drawLine(
            x1, y1 + 1,
            x2, y2 + 1,
            PURPLE
          );

        } else {

          canvas->drawLine(
            x1, y1,
            x2, y1,
            PURPLE
          );

          canvas->drawLine(
            x2, y1,
            x2, y2,
            PURPLE
          );
        }
      }
    }

    // Actual measured temperature

    bool previousValid = false;

    int previousX = 0;
    int previousY = 0;

    for (int i = 0; i < rt.sampleCount; i++) {

      const GraphSample &sample =
        rt.samples[i];

      float seconds =
        sample.elapsedMs / 1000.0f;

      if (
        seconds < start ||
        seconds > end ||
        !isfinite(sample.actual)
      ) {

        previousValid = false;
        continue;
      }

      int x = graphX(
        seconds,
        start,
        end
      );

      int y = graphY(
        sample.actual,
        top
      );

      if (previousValid) {

        canvas->drawLine(
          previousX,
          previousY,
          x,
          y,
          GREEN
        );

        canvas->drawLine(
          previousX,
          previousY - 1,
          x,
          y - 1,
          GREEN
        );
      }

      previousX = x;
      previousY = y;

      previousValid = true;
    }

    if (previousValid) {

      canvas->fillCircle(
        previousX,
        previousY,
        2,
        GREEN
      );
    }

    // Graph border

    canvas->drawRect(
      30,
      67,
      281,
      111,
      BORDER
    );

    // Time labels

    text(
      clockString((uint32_t)start),
      30,
      181,
      MUTED
    );

    centered(
      clockString(
        (uint32_t)((start + end) / 2.0f)
      ),
      170,
      181,
      MUTED
    );

    rightText(
      clockString((uint32_t)end),
      310,
      181,
      MUTED
    );
  }

  // ==========================================================
  // Reflow stages
  // ==========================================================

  void drawStages(Runtime &rt) {

    static const char *const labels[] = {

      "PREHEAT",
      "SOAK",
      "REFLOW",
      "COOL"
    };

    float time = rt.profileTime();

    int activeStage = -1;

    if (rt.running()) {

      if (time < rt.active.preheatEnd) {

        activeStage = 0;

      } else if (time < rt.active.soakEnd) {

        activeStage = 1;

      } else if (time < rt.active.reflowEnd) {

        activeStage = 2;

      } else {

        activeStage = 3;
      }
    }

    for (int i = 0; i < 4; i++) {

      int x = 5 + i * 78;

      bool selected = activeStage == i;

      canvas->fillRoundRect(
        x,
        194,
        76,
        19,
        3,
        selected ? SELECTED : PANEL
      );

      centered(
        labels[i],
        x + 38,
        200,
        selected ? GREEN : MUTED
      );
    }
  }

  // ==========================================================
  // Process screens
  // ==========================================================

  void drawProcess(
    Hardware &hw,
    Runtime &rt,
    ProfileManager &profiles,
    Storage &storage
  ) {

    String title;

    switch (screen) {

      case Screen::REFLOW:
        title = "Reflow";
        break;

      case Screen::BAKE:
        title = "Bake";
        break;

      case Screen::DEVICE_TEST:
        title = "Device Test";
        break;

      case Screen::PREHEATER:
        title = "Preheater";
        break;

      case Screen::GRAPH:
        title = "Live Graph";
        break;

      case Screen::SIMULATION:
        title = "Simulation";
        break;

      case Screen::CHARACTERIZE:

        if (calibrationTest == 1) {
          title = "Heating Rate";
        } else if (calibrationTest == 2) {
          title = "Passive Cooling";
        } else if (calibrationTest == 3) {
          title = "Fan Cooling";
        } else {
          title = "Thermal Test";
        }

        break;

      default:
        title = "Process";
        break;
    }

    String status = runStateName(rt.state);

    uint16_t statusColor = MUTED;

    if (rt.state == RunState::RUNNING) {

      status = rt.simulated
        ? "SIM " + String(rt.simulationSpeed) + "X"
        : "TRACKING";

      statusColor = GREEN;

    } else if (rt.state == RunState::FAULT) {

      statusColor = RED;

    } else if (rt.state == RunState::COMPLETE) {

      statusColor = GREEN;

    } else if (rt.state == RunState::CONFIRM) {

      statusColor = AMBER;
    }

    drawHeader(title, status, statusColor);

    // Live measurements

    float actual;

    if (isfinite(rt.current)) {

      actual = rt.current;

    } else if (rt.simulated) {

      actual = 25.0f;

    } else {

      actual = hw.temperature.valid
        ? hw.temperature.calibrated
        : NAN;
    }

    float requested = rt.target;

    if (
      !isfinite(requested) &&
      rt.hasTarget() &&
      rt.active.count > 0
    ) {

      // A reflow profile's meaningful target is its peak;
      // other modes hold their first setpoint.

      requested = rt.mode == Mode::REFLOW
        ? rt.active.peak()
        : rt.active.points[0].tempC;
    }

    text("ACTUAL C", 9, 30, GREEN);

    text(
      tempString(actual),
      9,
      43,
      GREEN,
      2
    );

    if (rt.hasTarget()) {

      text("TARGET C", 113, 30, PURPLE);

      text(
        tempString(requested),
        113,
        43,
        PURPLE,
        2
      );

    } else {

      text("RATE C/s", 113, 30, MUTED);

      float currentRate = rt.running()
        ? rt.rate
        : hw.temperature.rate;

      text(
        rateString(currentRate),
        113,
        43,
        WHITE,
        2
      );
    }

    text("ELAPSED", 224, 30, MUTED);

    rightText(
      clockString(rt.elapsedMs / 1000),
      309,
      46,
      WHITE,
      1
    );

    if (
      rt.mode == Mode::REFLOW &&
      rt.running()
    ) {

      rightText(
        "TAL " + String(rt.liquidusMs / 1000) + "s",
        309,
        56,
        AMBER
      );
    }

    drawGraph(hw, rt);

    // Information under graph

    if (rt.mode == Mode::CHARACTERIZE) {

      text(
        "HEAT " +
        rateString(rt.maximumHeatingRate),
        8,
        200,
        GREEN
      );

      rightText(
        "COOL " +
        rateString(rt.maximumCoolingRate),
        311,
        200,
        BLUE
      );

    } else if (rt.mode == Mode::GRAPH) {

      text(
        "WINDOW " + String(rt.graphWindowS) + "s",
        8,
        200,
        MUTED
      );

      rightText(
        "MAX " + tempString(rt.maximum) + " C",
        311,
        200,
        GREEN
      );

    } else if (
      rt.mode == Mode::REFLOW &&
      rt.running()
    ) {

      drawStages(rt);

    } else {

      String profileLabel =
        shorten(String(rt.active.name), 21);

      int position = 0;
      int total = 0;

      for (int i = 0; i < profiles.count; i++) {
        if (profiles.items[i].mode != rt.mode) continue;

        total++;

        if (i <= selectedProfile) position++;
      }

      if (
        rt.state == RunState::PREVIEW &&
        total > 1 &&
        selectedProfile < profiles.count &&
        profiles.items[selectedProfile].mode == rt.mode
      ) {
        profileLabel +=
          " " + String(position) +
          "/" + String(total);
      }

      text(
        profileLabel,
        9,
        200,
        WHITE
      );

      if (rt.mode == Mode::REFLOW) {

        rightText(
          "LIQ " +
          String((int)rt.active.liquidus) +
          " C",
          310,
          200,
          AMBER
        );

      } else {

        rightText(
          clockString(rt.durationS()),
          310,
          200,
          MUTED
        );
      }
    }

    // State-dependent controls

    switch (rt.state) {

      case RunState::PREVIEW: {

        int modeProfiles = 0;

        for (int i = 0; i < profiles.count; i++) {
          if (profiles.items[i].mode == rt.mode) {
            modeProfiles++;
          }
        }

        if (previewEditing) {

          drawFooter(
            "UP/DN TEMP",
            rt.simulated ? "OK SIMULATE" : "OK START",
            "BACK PROFILES"
          );

        } else if (
          rt.hasTarget() &&
          rt.mode != Mode::PREHEATER &&
          modeProfiles > 1
        ) {

          drawFooter(
            "UP/DN PROFILE",
            "OK ADJUST",
            "BACK"
          );

        } else {

          drawFooter(
            rt.hasTarget()
              ? "UP/DN ADJ"
              : "UP/DN TIME",
            rt.simulated ? "OK SIMULATE" : "OK START",
            "BACK"
          );
        }

        break;
      }

      case RunState::CONFIRM:

        drawConfirm(rt, storage);

        drawFooter(
          "",
          rt.simulated ? "OK SIMULATE" : "OK START",
          "BACK CANCEL"
        );

        break;

      case RunState::RUNNING:

        drawFooter(
          storage.logging ? "LOGGING" : "NO LOG",
          rt.simulated ? "SIMULATION" : "TRACK ONLY",
          "BACK STOP"
        );

        break;

      case RunState::COMPLETE:

        drawFooter(
          "COMPLETE",
          "OK PREVIEW",
          "BACK"
        );

        break;

      case RunState::STOPPED:

        drawFooter(
          "STOPPED",
          "OK PREVIEW",
          "BACK"
        );

        break;

      case RunState::FAULT:

        drawFooter(
          "SENSOR FAULT",
          "OK RESET",
          "BACK"
        );

        break;

      default:

        drawFooter(
          "",
          "OK PREVIEW",
          "BACK"
        );

        break;
    }
  }

  // ==========================================================
  // Process confirmation
  // ==========================================================

  void drawConfirm(
    Runtime &rt,
    Storage &storage
  ) {

    canvas->fillRoundRect(
      18,
      76,
      284,
      106,
      7,
      HEADER
    );

    canvas->drawRoundRect(
      18,
      76,
      284,
      106,
      7,
      GREEN
    );

    String title;

    if (rt.simulated) {

      title = "Start simulation?";

    } else if (!rt.hasTarget()) {

      title = "Start recording?";

    } else {

      title = "Start tracking?";
    }

    fontCentered(
      title,
      160,
      103,
      WHITE,
      &FreeSansBold9pt7b
    );

    if (rt.simulated) {

      centered(
        "Virtual temperature model",
        160,
        118,
        MUTED
      );

      centered(
        "No physical outputs",
        160,
        133,
        GREEN
      );

    } else {

      centered(
        "Temperature monitoring only",
        160,
        118,
        MUTED
      );

      centered(
        "Stock heater remains independent",
        160,
        133,
        AMBER
      );
    }

    centered(
      storage.filesystemReady
        ? "Session logging available"
        : "Storage unavailable - no log",
      160,
      157,
      storage.filesystemReady ? GREEN : AMBER
    );
  }

  // ==========================================================
  // Manual control
  // ==========================================================

  void drawManual(Hardware &hw) {

    bool stockSending =
      hw.stockBusy || sendingStock;

    drawHeader(
      "Manual",
      stockSending
        ? "SENDING"
        : hw.stockKnown
          ? "SYNCHRONIZED"
          : "VERIFY SET",
      hw.stockKnown ? GREEN : AMBER
    );

    drawCard(7, 32, 149, 76);
    drawCard(163, 32, 150, 76);

    centered(
      "PLATE TEMP",
      81,
      43,
      MUTED
    );

    fontCentered(
      hw.temperature.valid
        ? tempString(hw.temperature.calibrated)
        : "--.-",
      81,
      82,
      hw.temperature.valid ? GREEN : RED,
      &FreeSansBold12pt7b
    );

    centered(
      "C",
      81,
      92,
      MUTED
    );

    centered(
      "REQUESTED",
      238,
      43,
      MUTED
    );

    fontCentered(
      String(manualTarget),
      238,
      82,
      PURPLE,
      &FreeSansBold12pt7b
    );

    centered(
      "C",
      238,
      92,
      MUTED
    );

    drawValueRow(
      "Last setpoint estimate",
      String(hw.estimatedSetpoint) + " C",
      122,
      AMBER
    );

    drawValueRow(
      "Fan output",
      hw.fanPercent[0] > 0 ? "ON" : "OFF",
      140,
      GREEN
    );

    if (hw.stockBusy) {

      int total = max(
        1,
        (int)hw.stockTotal
      );

      int completed =
        total - (int)hw.stockRemaining;

      completed = constrain(
        completed,
        0,
        total
      );

      canvas->fillRoundRect(
        15,
        170,
        290,
        8,
        3,
        BORDER
      );

      canvas->fillRoundRect(
        15,
        170,
        completed * 290 / total,
        8,
        3,
        GREEN
      );

      centered(
        "Sending controller commands",
        160,
        190,
        WHITE
      );

    } else if (manualConfirm) {

      centered(
        "Confirm stock setpoint change?",
        160,
        169,
        AMBER
      );

      centered(
        "Verify result on stock display",
        160,
        190,
        MUTED
      );

    } else if (!hw.stockKnown) {

      centered(
        "Stock setpoint not verified",
        160,
        169,
        AMBER
      );

      centered(
        "Press OK to synchronize",
        160,
        190,
        MUTED
      );

    } else {

      centered(
        "Adjust requested setpoint",
        160,
        169,
        WHITE
      );

      centered(
        "Stock controller regulates heating",
        160,
        190,
        MUTED
      );
    }

    drawFooter(
      (!hw.stockKnown || manualConfirm || stockSending)
        ? ""
        : "UP/DN 5C",
      stockSending
        ? ""
        : "OK SEND",
      (hw.stockBusy || sendingStock)
        ? "BACK CANCEL"
        : "BACK"
    );
  }

  // ==========================================================
  // Stock controller synchronization
  // ==========================================================

  void drawStockSync(Hardware &hw) {

    drawHeader(
      "Stock Sync",
      "MANUAL",
      AMBER
    );

    centered(
      "STOCK DISPLAY SETPOINT",
      160,
      47,
      MUTED
    );

    drawCard(54, 66, 212, 66);

    fontCentered(
      isfinite(reference)
        ? String((int)roundf(reference)) + " C"
        : "--",
      160,
      108,
      GREEN,
      &FreeSansBold12pt7b
    );

    centered(
      "Match the SET value shown on",
      160,
      150,
      WHITE
    );

    centered(
      "the original hotplate controller.",
      160,
      165,
      WHITE
    );

    centered(
      "Do not enter the measured temperature.",
      160,
      190,
      AMBER
    );

    drawValueRow(
      "Controller estimate",
      String(hw.estimatedSetpoint) + " C",
      204,
      AMBER
    );

    drawFooter(
      "UP/DN 1C",
      "OK VERIFY",
      "BACK"
    );
  }

  // ==========================================================
  // Calibration menu
  // ==========================================================

  void drawCalibrationMenu(Hardware &hw) {

    static const char *const items[] = {

      "Temperature Offset",
      "Heating Rate",
      "Passive Cooling",
      "Fan Cooling",
      "Sensor Diagnostics"
    };

    drawHeader(
      "Calibration",
      hw.temperature.valid ? "SENSOR OK" : "FAULT",
      hw.temperature.valid ? GREEN : RED
    );

    for (int i = 0; i < 5; i++) {

      drawRow(
        items[i],
        33 + i * 26,
        subCursor == i
      );
    }

    canvas->drawFastHLine(
      10,
      165,
      300,
      BORDER
    );

    drawValueRow(
      "Current offset",
      String(hw.calibrationOffset, 1) + " C",
      177,
      GREEN
    );

    if (subCursor == 4) {

      drawValueRow(
        "Sensor input",
        String(hw.temperature.adcMv) + " mV",
        195,
        BLUE
      );

    } else {

      drawValueRow(
        "Temperature rate",
        rateString(hw.temperature.rate) + " C/s",
        195,
        WHITE
      );
    }

    drawFooter(
      "UP/DN NAV",
      "OK SELECT",
      "BACK"
    );
  }

  // ==========================================================
  // Temperature offset calibration
  // ==========================================================

  void drawOffset(Hardware &hw) {

    bool stable =
      hw.temperature.valid &&
      isfinite(hw.temperature.rate) &&
      fabsf(hw.temperature.rate) <= 0.3f;

    float newOffset =
      reference - hw.temperature.filtered;

    drawHeader(
      "Temp Calibration",
      stable ? "STABLE" : "WAIT",
      stable ? GREEN : AMBER
    );

    drawCard(7, 32, 149, 69);
    drawCard(163, 32, 150, 69);

    centered(
      "SENSOR C",
      81,
      43,
      MUTED
    );

    fontCentered(
      hw.temperature.valid
        ? tempString(hw.temperature.filtered)
        : "--.-",
      81,
      81,
      WHITE,
      &FreeSansBold12pt7b
    );

    centered(
      "REFERENCE C",
      238,
      43,
      MUTED
    );

    fontCentered(
      tempString(reference),
      238,
      81,
      GREEN,
      &FreeSansBold12pt7b
    );

    drawValueRow(
      "Stored offset",
      String(hw.calibrationOffset, 1) + " C",
      112,
      MUTED
    );

    drawValueRow(
      "New offset",
      hw.temperature.valid
        ? String(newOffset, 1) + " C"
        : "--",
      129,
      GREEN
    );

    drawValueRow(
      "Rate",
      rateString(hw.temperature.rate) + " C/s",
      146,
      stable ? GREEN : AMBER
    );

    canvas->drawFastHLine(
      10,
      162,
      300,
      BORDER
    );

    centered(
      "Match a known reference temperature.",
      160,
      172,
      WHITE
    );

    centered(
      stable
        ? "Temperature stable - ready to save."
        : "Wait for temperature to stabilize.",
      160,
      193,
      stable ? GREEN : AMBER
    );

    drawFooter(
      "UP/DN ADJ",
      "OK SAVE",
      "BACK"
    );
  }

  // ==========================================================
  // Session history
  // ==========================================================

  void drawHistory(Storage &storage) {

    drawHeader(
      "History",
      storage.filesystemReady ? "LITTLEFS" : "OFFLINE",
      storage.filesystemReady ? GREEN : RED
    );

    if (!storage.filesystemReady) {

      fontCentered(
        "Storage unavailable",
        160,
        96,
        WHITE,
        &FreeSansBold9pt7b
      );

      centered(
        "Initialize storage in Settings.",
        160,
        123,
        AMBER
      );

      drawFooter("", "", "BACK");

      return;
    }

    uint32_t ids[MAX_LOGS];
    int count = 0;

    for (
      uint32_t i = 0;
      i < MAX_LOGS &&
      i < storage.sequence;
      i++
    ) {

      uint32_t id = storage.sequence - i;

      String path =
        "/logs/session_" + String(id) + ".csv";

      if (LittleFS.exists(path.c_str())) {
        ids[count++] = id;
      }
    }

    if (count == 0) {

      centered(
        "No recorded sessions",
        160,
        105,
        MUTED
      );

      drawFooter(
        "",
        "SESSION LOGS",
        "BACK"
      );

      return;
    }

    subCursor = constrain(subCursor, 0, count - 1);

    int first = constrain(
      subCursor - 2,
      0,
      max(0, count - 6)
    );

    for (int row = 0; row < 6; row++) {

      int index = first + row;

      if (index >= count) break;

      drawRow(
        "SESSION " + String(ids[index]),
        40 + row * 24,
        index == subCursor,
        "CSV"
      );
    }

    centered(
      "Download CSV from the web interface.",
      160,
      197,
      MUTED
    );

    drawFooter(
      "UP/DN NAV",
      "SESSION LOGS",
      "BACK"
    );
  }

  // ==========================================================
  // Fan control
  // ==========================================================

  void drawFan(Hardware &hw) {

    drawHeader(
      "Fan Control",
      "MANUAL",
      MUTED
    );

    bool enabled = hw.fanPercent[0] > 0;

    drawCard(8, 36, 304, 89);

    text(
      "FAN 1 / PLATE COOLING",
      20,
      49,
      MUTED
    );

    fontText(
      enabled ? "ON" : "OFF",
      20,
      91,
      enabled ? GREEN : WHITE,
      &FreeSansBold12pt7b
    );

    rightText(
      String(hw.fanPercent[0]) + "%",
      294,
      75,
      enabled ? GREEN : MUTED,
      2
    );

    canvas->fillRoundRect(
      20,
      106,
      280,
      6,
      3,
      BORDER
    );

    if (enabled) {

      int width =
        hw.fanPercent[0] * 280 / 100;

      canvas->fillRoundRect(
        20,
        106,
        width,
        6,
        3,
        GREEN
      );
    }

    drawValueRow(
      "Fan 2",
      FAN2_PIN < 0 ? "NOT INSTALLED" : "AVAILABLE",
      143,
      FAN2_PIN < 0 ? DIM : GREEN
    );

    drawValueRow(
      "Control",
      FAN_PWM_VALIDATED ? "PWM" : "ON / OFF",
      165,
      WHITE
    );

    centered(
      "Output command - no RPM feedback",
      160,
      195,
      MUTED
    );

    drawFooter(
      "UP ON",
      "DOWN OFF",
      "BACK"
    );
  }

  // ==========================================================
  // Wi-Fi
  // ==========================================================

  void drawWifi() {

    bool connected =
      WiFi.status() == WL_CONNECTED;

    String accessPassword = setupPassword;

    if (!accessPassword.length()) {
      accessPassword = "--------";
    }

    drawHeader(
      "WiFi",
      portalActive
        ? "SETUP"
        : connected
          ? "CONNECTED"
          : "OFFLINE",
      portalActive
        ? AMBER
        : connected
          ? GREEN
          : MUTED
    );

    if (portalActive) {

      fontCentered(
        "WiFi Setup",
        160,
        58,
        WHITE,
        &FreeSansBold9pt7b
      );

      centered(
        "Connect your phone to:",
        160,
        74,
        MUTED
      );

      centered(
        "Lyrion-Setup",
        160,
        93,
        GREEN,
        2
      );

      centered(
        "Password",
        160,
        113,
        MUTED
      );

      centered(
        accessPassword,
        160,
        124,
        WHITE,
        3
      );

      centered(
        "Open the captive portal or visit",
        160,
        153,
        MUTED
      );

      centered(
        "192.168.4.1",
        160,
        171,
        GREEN,
        2
      );

      drawFooter(
        "",
        "SETUP ACTIVE",
        "BACK CANCEL"
      );

      return;
    }

    if (connected) {

      drawValueRow(
        "Network",
        shorten(WiFi.SSID(), 25),
        42,
        WHITE
      );

      drawValueRow(
        "IP address",
        WiFi.localIP().toString(),
        65,
        GREEN
      );

      drawValueRow(
        "Signal",
        String(WiFi.RSSI()) + " dBm",
        88,
        WHITE
      );

      canvas->drawFastHLine(
        12,
        108,
        296,
        BORDER
      );

      drawValueRow(
        "Web username",
        "admin",
        116,
        WHITE
      );

      text("Web password", 13, 144, MUTED);

      rightText(
        accessPassword,
        306,
        137,
        GREEN,
        3
      );

      centered(
        "http://" + WiFi.localIP().toString(),
        160,
        177,
        GREEN
      );

      centered(
        "DOWN disconnects WiFi",
        160,
        198,
        MUTED
      );

    } else {

      fontCentered(
        "WiFi disconnected",
        160,
        65,
        WHITE,
        &FreeSansBold9pt7b
      );

      centered(
        "WiFi is optional.",
        160,
        90,
        MUTED
      );

      centered(
        "OK - Configure a network",
        160,
        124,
        GREEN
      );

      centered(
        "UP - Connect saved network",
        160,
        149,
        WHITE
      );

      centered(
        "DOWN - Disable WiFi",
        160,
        174,
        MUTED
      );
    }

    drawFooter(
      "UP CONNECT",
      "OK SETUP",
      "BACK"
    );
  }

  // ==========================================================
  // Settings
  // ==========================================================

  void drawSettings() {

    drawHeader(
      "Settings",
      LYRION_VERSION,
      MUTED
    );

    static const char *const items[] = {

      "Device Information",
      "Update Firmware",
      "Initialize Storage",
      "Reset Calibration"
    };

    for (int i = 0; i < 4; i++) {

      drawRow(
        items[i],
        38 + i * 31,
        subCursor == i
      );
    }

    if (resetConfirm) {

      canvas->fillRoundRect(
        8,
        160,
        304,
        51,
        5,
        HOT_ZONE
      );

      centered(
        "RESET CALIBRATION?",
        160,
        170,
        RED
      );

      centered(
        "Temperature offset will be set to 0.",
        160,
        190,
        AMBER
      );

      drawFooter(
        "",
        "OK RESET",
        "BACK CANCEL"
      );

    } else if (formattingConfirm) {

      canvas->fillRoundRect(
        8,
        160,
        304,
        51,
        5,
        HOT_ZONE
      );

      centered(
        "ERASE FILESYSTEM?",
        160,
        170,
        RED
      );

      centered(
        "Profiles, logs and web files will be lost.",
        160,
        190,
        AMBER
      );

      drawFooter(
        "",
        "OK ERASE",
        "BACK CANCEL"
      );

    } else {

      centered(
        "LYRION REFLOW",
        160,
        180,
        GREEN
      );

      centered(
        "ESP32-S3 THERMAL INSTRUMENT",
        160,
        198,
        MUTED
      );

      drawFooter(
        "UP/DN NAV",
        "OK SELECT",
        "BACK"
      );
    }
  }

  // ==========================================================
  // Device information
  // ==========================================================

  void drawDeviceInfo(
    Storage &storage,
    ProfileManager &profiles
  ) {

    drawHeader(
      "Device Info",
      "SYSTEM",
      GREEN
    );

    drawValueRow(
      "Firmware",
      LYRION_VERSION,
      37,
      GREEN
    );

    drawValueRow(
      "Processor",
      String(ESP.getChipModel()),
      55
    );

    drawValueRow(
      "CPU",
      String(ESP.getCpuFreqMHz()) + " MHz",
      73
    );

    drawValueRow(
      "Flash",
      String(ESP.getFlashChipSize() / 1048576UL) +
      " MB",
      91
    );

    drawValueRow(
      "PSRAM",
      String(ESP.getPsramSize() / 1048576UL) +
      " MB",
      109
    );

    drawValueRow(
      "Free heap",
      String(ESP.getFreeHeap() / 1024UL) +
      " KB",
      127
    );

    drawValueRow(
      "Filesystem",
      storage.filesystemReady
        ? "READY"
        : "NOT MOUNTED",
      145,
      storage.filesystemReady ? GREEN : AMBER
    );

    drawValueRow(
      "Free storage",
      storage.filesystemReady
        ? String(storage.freeBytes() / 1024UL) + " KB"
        : "--",
      163
    );

    drawValueRow(
      "Profiles",
      String(profiles.count),
      181
    );

    drawValueRow(
      "Display",
      "ST7789 320x240",
      199,
      MUTED
    );

    drawFooter(
      "",
      "SYSTEM INFO",
      "BACK"
    );
  }

  // ==========================================================
  // Firmware information
  // ==========================================================

  void drawFirmware() {

    drawHeader(
      "Firmware",
      "USB",
      GREEN
    );

    fontCentered(
      "Lyrion Reflow",
      160,
      63,
      WHITE,
      &FreeSansBold12pt7b
    );

    centered(
      LYRION_VERSION,
      160,
      83,
      GREEN
    );

    canvas->drawFastHLine(
      15,
      108,
      290,
      BORDER
    );

    centered(
      "Connect the device using USB.",
      160,
      126,
      WHITE
    );

    centered(
      "Use Arduino IDE to upload firmware.",
      160,
      146,
      WHITE
    );

    centered(
      "Web USB installer not yet available.",
      160,
      175,
      AMBER
    );

    centered(
      "Wireless updates disabled.",
      160,
      195,
      MUTED
    );

    drawFooter(
      "",
      "USB UPDATE",
      "BACK"
    );
  }
};