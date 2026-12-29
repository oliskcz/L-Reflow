#pragma once

#include "Config.h"
#include "Hardware.h"
#include "I18n.h"
#include "Profiles.h"
#include "Storage.h"
#include "Runtime.h"

#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <U8g2_for_Adafruit_GFX.h>

#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSans12pt7b.h>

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
  int stockMinEdit = STOCK_DEFAULT_MIN;

  float reference = 25.0f;

  int calibrationTest = 0;
  int calibrationStep = 0;
  uint8_t calibrationDoneMask = 0;
  Screen returnScreen = Screen::TOOLS;

  bool dirty = true;

  bool formattingConfirm = false;
  bool resetConfirm = false;

  bool sendingStock = false;

  // In a process preview, OK enters temperature-adjust mode:
  // UP/DN then shifts the previewed profile instead of
  // cycling profiles. BACK returns to profile selection.
  bool previewEditing = false;

  bool portalActive = false;

  uint8_t themeIndex = 0;
  bool showHints = true;
  uint8_t brightness = 100;
  uint8_t langIndex = 0;
  bool postRunCoolTo60 = true;

  String setupPassword;

  void setLang(uint8_t index) {
    langIndex = index % LANG_COUNT;
    applyU8g2Font();
    dirty = true;
  }

  void setBrightness(uint8_t pct) {
    brightness = constrain((int)pct, 25, 100);
    uint8_t duty = (uint8_t)((uint32_t)brightness * 255 / 100);
    analogWrite(TFT_BL, duty);
    dirty = true;
  }

  static const char* themeName(uint8_t index) {
    switch (index % 5) {
      case 1: return "Blue";
      case 2: return "Red";
      case 3: return "Yellow";
      case 4: return "Orange";
      default: return "Green";
    }
  }

  void setTheme(uint8_t index) {
    themeIndex = index % 5;

    switch (themeIndex) {
      case 1:
        GREEN = rgb565(100, 181, 246);
        SELECTED = rgb565(18, 36, 54);
        break;
      case 2:
        GREEN = rgb565(255, 107, 107);
        SELECTED = rgb565(52, 22, 22);
        break;
      case 3:
        GREEN = rgb565(247, 212, 74);
        SELECTED = rgb565(50, 44, 16);
        break;
      case 4:
        GREEN = rgb565(255, 152, 72);
        SELECTED = rgb565(54, 32, 16);
        break;
      default:
        GREEN = Theme::GREEN;
        SELECTED = Theme::SELECTED;
        break;
    }

    dirty = true;
  }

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

    u8g2.begin(*canvas);
    u8g2.setFontMode(1);
    u8g2.setFontDirection(0);
    applyU8g2Font();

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

      case Screen::TOOLS:
        drawTools(hw);
        break;

      case Screen::SYSTEM:
        drawSystem();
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

      case Screen::STOCK_MIN:
        drawStockMin(hw, storage);
        break;

      case Screen::CALIBRATION:
        drawCalibrationMenu(hw, storage);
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

  static constexpr int MENU_COUNT = 6;
  static constexpr int VISIBLE_ROWS = 6;

  Adafruit_ST7789 display =
    Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);

  GFXcanvas16 *canvas = nullptr;

  U8G2_FOR_ADAFRUIT_GFX u8g2;

  uint16_t *previousFrame = nullptr;

  void applyU8g2Font() {
    switch (langIndex % LANG_COUNT) {
      case 2:
        u8g2.setFont(u8g2_font_unifont_t_cyrillic);
        break;
      case 3:
        u8g2.setFont(u8g2_font_wqy12_t_gb2312a);
        break;
      default:
        u8g2.setFont(u8g2_font_unifont_t_extended);
        break;
    }
  }

  void utf8Text(
    const String &value,
    int x,
    int baseline,
    uint16_t color = 0
  ) {
    if (color == 0) color = WHITE;
    u8g2.setFontMode(1);
    u8g2.setForegroundColor(color);
    u8g2.drawUTF8(x, baseline, value.c_str());
  }

  void utf8Right(
    const String &value,
    int rightX,
    int baseline,
    uint16_t color = 0
  ) {
    if (color == 0) color = WHITE;
    u8g2.setFontMode(1);
    u8g2.setForegroundColor(color);
    int w = u8g2.getUTF8Width(value.c_str());
    u8g2.drawUTF8(rightX - w, baseline, value.c_str());
  }

  void utf8Centered(
    const String &value,
    int centerX,
    int baseline,
    uint16_t color = 0
  ) {
    if (color == 0) color = WHITE;
    u8g2.setFontMode(1);
    u8g2.setForegroundColor(color);
    int w = u8g2.getUTF8Width(value.c_str());
    u8g2.drawUTF8(centerX - w / 2, baseline, value.c_str());
  }

  String message;

  uint32_t messageUntil = 0;

  // ==========================================================
  // Industrial dark theme - aliases to shared palette
  // ==========================================================

  static constexpr uint16_t BG       = Theme::BG;
  static constexpr uint16_t PANEL    = Theme::PANEL;
  static constexpr uint16_t HEADER   = Theme::HEADER;

  uint16_t SELECTED = Theme::SELECTED;
  uint16_t GREEN    = Theme::GREEN;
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
    unsigned int maxChars
  ) {
    unsigned int chars = 0;
    unsigned int len = value.length();

    for (unsigned int i = 0; i < len; i++) {
      if (((uint8_t)value[i] & 0xC0) != 0x80) {
        chars++;
      }
    }

    if (chars <= maxChars) {
      return value;
    }

    if (maxChars < 4) {
      return utf8Prefix(value, maxChars);
    }

    unsigned int keep = maxChars - 3;
    unsigned int seen = 0;
    unsigned int end = 0;

    while (end < len) {
      if (((uint8_t)value[end] & 0xC0) != 0x80) {
        if (seen >= keep) break;
        seen++;
      }
      end++;
    }

    return value.substring(0, end) + "...";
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
    uint16_t statusColor = 0
  ) {
    if (statusColor == 0) {
      statusColor = GREEN;
    }

    canvas->fillRect(0, 0, WIDTH, 24, HEADER);

    canvas->fillRect(0, 0, 3, 24, GREEN);

    utf8Text(title, 10, 17, WHITE);

    bool wifiUp = WiFi.status() == WL_CONNECTED;

    canvas->fillCircle(
      310,
      12,
      3,
      wifiUp ? GREEN : DIM
    );

    if (status.length()) {

      String badge = status;

      if ((statusColor == RED || statusColor == AMBER) && !badge.startsWith("!")) {
        badge = "! " + badge;
      }

      utf8Right(badge, 301, 16, statusColor);
    }

    canvas->drawFastHLine(
      0,
      23,
      WIDTH,
      BORDER
    );
  }

  void drawFooter(
    const String &left,
    const String &middle,
    const String &right
  ) {
    // Always show footer on destructive confirmations so OK/Cancel stay visible.
    if (!showHints && !resetConfirm && !formattingConfirm) {
      return;
    }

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

    utf8Text(left, 8, 233, WHITE);

    if (middle.length()) {
      int mw = u8g2.getUTF8Width(middle.c_str()) + 14;
      canvas->fillRoundRect(160 - mw / 2, 221, mw, 17, 3, SELECTED);
      utf8Centered(middle, 160, 233, GREEN);
    }

    utf8Right(right, 312, 233, MUTED);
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

    // On process screens keep the toast tucked right under the header
    // so it never blocks the live temperature graph.
    int y = isProcessScreen() ? 27 : 192;
    int h = isProcessScreen() ? 19 : 22;

    canvas->fillRoundRect(
      6,
      y,
      308,
      h,
      4,
      SELECTED
    );

    canvas->drawRoundRect(
      6,
      y,
      308,
      h,
      4,
      GREEN
    );

    centered(
      shorten(message, 48),
      160,
      y + (h - 8) / 2,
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

    utf8Text(
      label,
      15,
      y + 15,
      selected ? WHITE : MUTED
    );

    if (value.length()) {

      utf8Right(value, 304, y + 15, selected ? GREEN : MUTED);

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
      "LYRION REFLOW",
      160,
      136,
      WHITE,
      &FreeSans12pt7b
    );

    centered(
      "REFLOW CONTROL",
      160,
      153,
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

    const char *const labels[] = {
      tr(langIndex, TextId::REFLOW),
      tr(langIndex, TextId::BAKE),
      tr(langIndex, TextId::STOCK_SYNC),
      tr(langIndex, TextId::LIVE_GRAPH),
      tr(langIndex, TextId::TOOLS),
      tr(langIndex, TextId::SYSTEM)
    };

    bool connected =
      WiFi.status() == WL_CONNECTED;

    drawHeader(
      tr(langIndex, TextId::TITLE_HOME),
      connected ? tr(langIndex, TextId::ONLINE) : "",
      GREEN
    );

    // Temperature strip

    canvas->fillRect(
      0,
      24,
      WIDTH,
      49,
      PANEL
    );

    bool isHot = hw.temperature.valid && hw.temperature.calibrated >= 50.0f;

    utf8Text(
      !hw.temperature.valid
        ? tr(langIndex, TextId::SENSOR_FAULT)
        : isHot
          ? "! HOT"
          : tr(langIndex, TextId::PLATE_TEMP),
      10,
      39,
      !hw.temperature.valid ? RED : (isHot ? AMBER : MUTED)
    );

    String temperature = hw.temperature.valid
      ? tempString(hw.temperature.calibrated)
      : "--.-";

    fontText(
      temperature,
      9,
      64,
      hw.temperature.valid ? GREEN : RED,
      &FreeSans12pt7b
    );

    text("C", 98, 52, MUTED);

    canvas->drawFastVLine(
      116,
      31,
      33,
      BORDER
    );

    utf8Text(tr(langIndex, TextId::RATE), 129, 39, MUTED);

    text(
      hw.temperature.valid
        ? rateString(hw.temperature.rate)
        : "--",
      129,
      50,
      WHITE,
      2
    );

    canvas->drawFastVLine(
      229,
      31,
      33,
      BORDER
    );

    utf8Text(tr(langIndex, TextId::FAN), 243, 39, MUTED);

    utf8Text(
      hw.fanPercent[0] > 0
        ? String("* ") + tr(langIndex, TextId::ON)
        : tr(langIndex, TextId::OFF),
      243,
      62,
      hw.fanPercent[0] > 0 ? GREEN : MUTED
    );

    // Compact 6-item main menu (zero scrolling)

    cursor = constrain(cursor, 0, MENU_COUNT - 1);

    for (int row = 0; row < MENU_COUNT; row++) {

      String value;

      if (row == 2) {
        value = hw.stockKnown
          ? String(hw.estimatedSetpoint) + " C"
          : "! SYNC";
      }

      if (row == 5 && connected) {
        value = WiFi.localIP().toString();
      }

      drawRow(
        labels[row],
        77 + row * 23,
        cursor == row,
        value
      );
    }

    drawFooter(
      tr(langIndex, TextId::HINT_NAV),
      tr(langIndex, TextId::HINT_SELECT),
      String(cursor + 1) + "/" + String(MENU_COUNT)
    );
  }

  void drawTools(Hardware &hw) {

    const char *const labels[] = {
      tr(langIndex, TextId::MANUAL),
      tr(langIndex, TextId::PREHEATER),
      tr(langIndex, TextId::DEVICE_TEST),
      tr(langIndex, TextId::SIMULATION),
      tr(langIndex, TextId::FAN_CONTROL),
      tr(langIndex, TextId::CALIBRATION),
      tr(langIndex, TextId::HISTORY)
    };

    drawHeader(tr(langIndex, TextId::TOOLS), "", GREEN);

    int sel = constrain(subCursor, 0, 6);

    for (int i = 0; i < 7; i++) {

      String value;

      if (i == 0 && !hw.stockKnown) {
        value = "! SYNC";
      } else if (i == 3) {
        value = "SIM";
      } else if (i == 4) {
        value = hw.fanPercent[0] > 0
          ? String("* ") + tr(langIndex, TextId::ON)
          : String(tr(langIndex, TextId::OFF));
      }

      drawRow(
        labels[i],
        29 + i * 26,
        sel == i,
        value
      );
    }

    drawFooter(
      tr(langIndex, TextId::HINT_NAV),
      tr(langIndex, TextId::HINT_SELECT),
      tr(langIndex, TextId::HINT_BACK)
    );
  }

  void drawSystem() {

    const char *const labels[] = {
      tr(langIndex, TextId::SETUP_WIFI),
      tr(langIndex, TextId::SETTINGS)
    };

    bool connected = WiFi.status() == WL_CONNECTED;

    drawHeader(
      tr(langIndex, TextId::SYSTEM),
      connected ? "WIFI" : "",
      GREEN
    );

    int sel = constrain(subCursor, 0, 1);

    for (int i = 0; i < 2; i++) {

      String value;

      if (i == 0) {
        value = connected ? WiFi.localIP().toString() : tr(langIndex, TextId::OFF);
      }

      drawRow(
        labels[i],
        42 + i * 32,
        sel == i,
        value
      );
    }

    centered(
      "LYRION REFLOW",
      160,
      178,
      GREEN
    );

    centered(
      String("Firmware ") + LYRION_VERSION,
      160,
      196,
      MUTED
    );

    drawFooter(
      tr(langIndex, TextId::HINT_NAV),
      tr(langIndex, TextId::HINT_SELECT),
      tr(langIndex, TextId::HINT_BACK)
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

    if (
      rt.state == RunState::PREVIEW &&
      rt.hasOriginalProfile
    ) {
      for (int i = 0; i < rt.originalProfile.count; i++) {
        float point = rt.originalProfile.points[i].tempC;
        if (isfinite(point)) {
          peak = max(peak, point);
        }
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

    // Original unshifted profile reference (shown in preview while adjusting temp)

    if (
      rt.state == RunState::PREVIEW &&
      rt.hasTarget() &&
      rt.hasOriginalProfile &&
      rt.originalProfile.count >= 2
    ) {

      for (int i = 1; i < rt.originalProfile.count; i++) {

        const ProfilePoint &a =
          rt.originalProfile.points[i - 1];

        const ProfilePoint &b =
          rt.originalProfile.points[i];

        float timeA =
          a.timeS * rt.timeScale / 100.0f;

        float timeB =
          b.timeS * rt.timeScale / 100.0f;

        int x1 = graphX(timeA, start, end);
        int x2 = graphX(timeB, start, end);

        int y1 = graphY(a.tempC, top);
        int y2 = graphY(b.tempC, top);

        if (rt.mode == Mode::REFLOW) {
          canvas->drawLine(x1, y1, x2, y2, GREEN);
        } else {
          canvas->drawLine(x1, y1, x2, y1, GREEN);
          canvas->drawLine(x2, y1, x2, y2, GREEN);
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

    const int pillY = showHints ? 191 : 194;
    const int pillH = showHints ? 14 : 18;
    const int pillTextY = pillY + (pillH - 7) / 2;

    for (int i = 0; i < 4; i++) {

      int x = 5 + i * 78;

      bool selected = activeStage == i;

      canvas->fillRoundRect(
        x,
        pillY,
        76,
        pillH,
        3,
        selected ? SELECTED : PANEL
      );

      centered(
        labels[i],
        x + 38,
        pillTextY,
        selected ? GREEN : MUTED
      );
    }

    // Active profile name and liquidus temperature below stage pills
    const int infoY = showHints ? 208 : 221;
    text(
      shorten(String(rt.active.name), 28),
      8,
      infoY,
      WHITE
    );

    if (rt.active.liquidus > 0.0f) {
      rightText(
        "LIQ " + String((int)roundf(rt.active.liquidus)) + "C",
        311,
        infoY,
        AMBER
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
        title = tr(langIndex, TextId::REFLOW);
        break;

      case Screen::BAKE:
        title = tr(langIndex, TextId::BAKE);
        break;

      case Screen::DEVICE_TEST:
        title = tr(langIndex, TextId::DEVICE_TEST);
        break;

      case Screen::PREHEATER:
        title = tr(langIndex, TextId::PREHEATER);
        break;

      case Screen::GRAPH:
        title = tr(langIndex, TextId::LIVE_GRAPH);
        break;

      case Screen::SIMULATION:
        title = tr(langIndex, TextId::SIMULATION);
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

    if (rt.state == RunState::PREVIEW && rt.hasTarget() && rt.active.count > 0) {
      String summary =
        "PK " + String((int)rt.active.peak()) + "C  " + clockString(rt.durationS());
      rightText(summary, 309, 57, MUTED);
    }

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
        shorten(String(rt.active.name), 20);

      int position = 0;
      int total = 0;

      {
        ProfileManager::Lock lock(profiles.mutex);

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
            " (" + String(position) +
            "/" + String(total) + ")";
        }
      }

      // Show selected profile prominently inside a highlighted strip
      canvas->fillRoundRect(
        6,
        193,
        308,
        21,
        4,
        SELECTED
      );

      canvas->fillRect(
        6,
        196,
        3,
        15,
        GREEN
      );

      utf8Text(
        profileLabel,
        14,
        208,
        WHITE
      );

      if (rt.mode == Mode::REFLOW) {

        rightText(
          "LIQ " +
          String((int)rt.active.liquidus) +
          "C",
          308,
          200,
          AMBER
        );

      } else {

        rightText(
          clockString(rt.durationS()),
          308,
          200,
          MUTED
        );
      }
    }

    // State-dependent controls

    switch (rt.state) {

      case RunState::PREVIEW: {

        int modeProfiles = 0;

        {
          ProfileManager::Lock lock(profiles.mutex);
          for (int i = 0; i < profiles.count; i++) {
            if (profiles.items[i].mode == rt.mode) {
              modeProfiles++;
            }
          }
        }

        if (previewEditing) {

          drawFooter(
            tr(langIndex, TextId::HINT_UPDN_TEMP),
            rt.simulated ? tr(langIndex, TextId::HINT_OK_SIMULATE) : tr(langIndex, TextId::HINT_OK_START),
            tr(langIndex, TextId::HINT_BACK_PROFILES)
          );

        } else if (
          rt.hasTarget() &&
          rt.mode != Mode::PREHEATER &&
          modeProfiles > 1
        ) {

          drawFooter(
            tr(langIndex, TextId::HINT_UPDN_PROFILE),
            tr(langIndex, TextId::HINT_OK_ADJUST),
            tr(langIndex, TextId::HINT_BACK)
          );

        } else {

          drawFooter(
            rt.hasTarget()
              ? tr(langIndex, TextId::HINT_UPDN_ADJ)
              : tr(langIndex, TextId::HINT_UPDN_TIME),
            rt.simulated ? tr(langIndex, TextId::HINT_OK_SIMULATE) : tr(langIndex, TextId::HINT_OK_START),
            tr(langIndex, TextId::HINT_BACK)
          );
        }

        break;
      }

      case RunState::RUNNING:

        drawFooter(
          storage.logging ? tr(langIndex, TextId::LOGGING) : tr(langIndex, TextId::NO_LOG),
          rt.simulated
            ? tr(langIndex, TextId::SIM_MODE)
            : (rt.hasTarget() && rt.closedLoopEnabled)
              ? (hw.stockKnown ? String("AUTO LOOP") : String("FAN ONLY"))
              : tr(langIndex, TextId::TRACK_ONLY),
          tr(langIndex, TextId::HINT_BACK_STOP)
        );

        break;

      case RunState::COMPLETE:

        drawFooter(
          tr(langIndex, TextId::COMPLETE),
          tr(langIndex, TextId::HINT_OK_PREVIEW),
          tr(langIndex, TextId::HINT_BACK)
        );

        break;

      case RunState::STOPPED:

        drawFooter(
          tr(langIndex, TextId::STOPPED),
          tr(langIndex, TextId::HINT_OK_PREVIEW),
          tr(langIndex, TextId::HINT_BACK)
        );

        break;

      case RunState::FAULT:

        drawFooter(
          tr(langIndex, TextId::FAULT),
          tr(langIndex, TextId::HINT_OK_RESET),
          tr(langIndex, TextId::HINT_BACK)
        );

        break;

      default:

        drawFooter(
          "",
          tr(langIndex, TextId::HINT_OK_PREVIEW),
          tr(langIndex, TextId::HINT_BACK)
        );

        break;
    }
  }

  // ==========================================================
  // Manual control
  // ==========================================================

  void drawManual(Hardware &hw) {

    bool stockSending =
      hw.stockBusy || sendingStock;

    drawHeader(
      tr(langIndex, TextId::MANUAL),
      stockSending
        ? tr(langIndex, TextId::SENDING)
        : hw.stockKnown
          ? tr(langIndex, TextId::SYNCHRONIZED)
          : tr(langIndex, TextId::SETUP),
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
      &FreeSans12pt7b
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
      &FreeSans12pt7b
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
      String(hw.fanPercent[0]) + "%",
      140,
      hw.fanPercent[0] > 0 ? GREEN : MUTED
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

    } else if (!hw.stockKnown) {

      centered(
        "! Stock setpoint not verified",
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
      (!hw.stockKnown || stockSending)
        ? ""
        : tr(langIndex, TextId::HINT_UPDN_ADJ),
      stockSending
        ? ""
        : tr(langIndex, TextId::HINT_OK_SEND),
      (hw.stockBusy || sendingStock)
        ? tr(langIndex, TextId::HINT_BACK_CANCEL)
        : tr(langIndex, TextId::HINT_BACK)
    );
  }

  // ==========================================================
  // Stock controller synchronization
  // ==========================================================

  void drawStockSync(Hardware &hw) {

    drawHeader(
      tr(langIndex, TextId::STOCK_SYNC),
      tr(langIndex, TextId::MANUAL),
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
      &FreeSans12pt7b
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
      tr(langIndex, TextId::HINT_UPDN_ADJ),
      tr(langIndex, TextId::HINT_OK_VERIFY),
      tr(langIndex, TextId::HINT_BACK)
    );
  }

  // ==========================================================
  // Stock controller minimum setpoint setup
  // ==========================================================

  void drawStockMin(Hardware &hw, Storage &storage) {

    drawHeader(
      "STOCK MIN LIMIT",
      "STEP 1 / 8",
      AMBER
    );

    centered(
      "LOWEST STOCK SETPOINT",
      160,
      47,
      MUTED
    );

    drawCard(54, 66, 212, 66);

    fontCentered(
      String(stockMinEdit) + " C",
      160,
      108,
      GREEN,
      &FreeSans12pt7b
    );

    centered(
      "Set the minimum temperature",
      160,
      148,
      WHITE
    );

    centered(
      "accepted by your stock controller.",
      160,
      163,
      WHITE
    );

    centered(
      "Prevents setpoint desync on cool.",
      160,
      184,
      AMBER
    );

    drawValueRow(
      "Saved limit",
      String(storage.stockMin) + " C",
      202,
      MUTED
    );

    drawFooter(
      tr(langIndex, TextId::HINT_UPDN_ADJ),
      tr(langIndex, TextId::HINT_OK_SAVE),
      tr(langIndex, TextId::HINT_BACK)
    );
  }

  // ==========================================================
  // Calibration menu (guided 8-step checklist)
  // ==========================================================

  void drawCalibrationMenu(Hardware &hw, Storage &storage) {

    static constexpr int STEP_COUNT = 8;
    static constexpr int VISIBLE = 5;

    static const char *const items[STEP_COUNT] = {
      "1. Stock Min Limit",
      "2. Sync Stock Set",
      "3. Sensor Check",
      "4. Temp Offset",
      "5. Heating Rate",
      "6. Passive Cool",
      "7. Fan Cooling",
      "8. Step Verify"
    };

    static const char *const hints[STEP_COUNT] = {
      "Match stock controller lowest C",
      "Enter SET shown on stock display",
      "Check ADC mV and raw sensor C",
      "Match external meter at 150-200 C",
      "Record heat-up to ~260 C (CSV)",
      "Cool from ~230 C (fan auto OFF)",
      "Cool from ~230 C (fan auto 100%)",
      "Run 40-80-40 C closed-loop check"
    };

    subCursor = constrain(subCursor, 0, STEP_COUNT - 1);

    int first = constrain(
      subCursor - 2,
      0,
      STEP_COUNT - VISIBLE
    );

    drawHeader(
      tr(langIndex, TextId::CALIBRATION),
      String("STEP ") + String(subCursor + 1) + "/" + String(STEP_COUNT),
      hw.temperature.valid ? GREEN : RED
    );

    for (int row = 0; row < VISIBLE; row++) {

      int i = first + row;
      String badge;

      switch (i) {
        case 0:
          badge = String(hw.stockMinSetpoint) + "C";
          break;
        case 1:
          badge = hw.stockKnown ? "SYNC" : "TODO";
          break;
        case 2:
          badge = hw.temperature.valid ? "OK" : "ERR";
          break;
        case 3:
          badge =
            String(hw.calibrationOffset >= 0 ? "+" : "") +
            String(hw.calibrationOffset, 1) + "C";
          break;
        default:
          badge = (calibrationDoneMask & (1 << i)) ? "DONE" : "RUN";
          break;
      }

      drawRow(
        items[i],
        31 + row * 24,
        subCursor == i,
        badge
      );
    }

    canvas->drawFastHLine(
      10,
      154,
      300,
      BORDER
    );

    centered(
      hints[subCursor],
      160,
      162,
      AMBER
    );

    if (subCursor == 2) {

      String sensorInfo =
        String(hw.temperature.adcMv) + "mV  " +
        (isfinite(hw.temperature.raw)
          ? String(hw.temperature.raw, 1) + "C"
          : "--");

      drawValueRow(
        "Sensor raw",
        sensorInfo,
        186,
        BLUE
      );

    } else {

      String liveInfo =
        (hw.temperature.valid
          ? String(hw.temperature.calibrated, 1) + "C"
          : "FAULT") +
        "  " + rateString(hw.temperature.rate) + "C/s";

      drawValueRow(
        "Plate / Rate",
        liveInfo,
        186,
        hw.temperature.valid ? WHITE : RED
      );
    }

    drawFooter(
      tr(langIndex, TextId::HINT_NAV),
      tr(langIndex, TextId::HINT_SELECT),
      tr(langIndex, TextId::HINT_BACK)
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
      tr(langIndex, TextId::TEMP_CALIBRATION),
      stable ? tr(langIndex, TextId::STABLE) : tr(langIndex, TextId::WAIT),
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
      &FreeSans12pt7b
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
      &FreeSans12pt7b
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
      tr(langIndex, TextId::HINT_UPDN_ADJ),
      tr(langIndex, TextId::HINT_OK_SAVE),
      tr(langIndex, TextId::HINT_BACK)
    );
  }

  // ==========================================================
  // Session history
  // ==========================================================

  void drawHistory(Storage &storage) {

    drawHeader(
      tr(langIndex, TextId::HISTORY),
      storage.filesystemReady ? "LITTLEFS" : tr(langIndex, TextId::OFFLINE),
      storage.filesystemReady ? GREEN : RED
    );

    if (!storage.filesystemReady) {

      fontCentered(
        "Storage unavailable",
        160,
        96,
        WHITE,
        &FreeSans9pt7b
      );

      centered(
        "Initialize storage in Settings.",
        160,
        123,
        AMBER
      );

      drawFooter("", "", tr(langIndex, TextId::HINT_BACK));

      return;
    }

    uint32_t ids[MAX_LOGS];
    int count = 0;
    uint32_t seq = storage.getSequence();

    for (
      uint32_t i = 0;
      i < MAX_LOGS &&
      i < seq;
      i++
    ) {

      uint32_t id = seq - i;

      String path =
        "/logs/session_" + String(id) + ".csv";

      if (storage.exists(path.c_str())) {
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
        tr(langIndex, TextId::SESSION_LOGS),
        tr(langIndex, TextId::HINT_BACK)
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
      tr(langIndex, TextId::HINT_NAV),
      tr(langIndex, TextId::SESSION_LOGS),
      tr(langIndex, TextId::HINT_BACK)
    );
  }

  // ==========================================================
  // Fan control
  // ==========================================================

  void drawFan(Hardware &hw) {

    drawHeader(
      tr(langIndex, TextId::FAN_CONTROL),
      tr(langIndex, TextId::MANUAL),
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
      &FreeSans12pt7b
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

    if (FAN_PWM_VALIDATED) {
      drawFooter(
        "UP/DN +/-10%",
        "OK 0/100%",
        tr(langIndex, TextId::HINT_BACK)
      );
    } else {
      drawFooter(
        tr(langIndex, TextId::HINT_UP_ON),
        tr(langIndex, TextId::HINT_DOWN_OFF),
        tr(langIndex, TextId::HINT_BACK)
      );
    }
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
      tr(langIndex, TextId::WIFI),
      portalActive
        ? tr(langIndex, TextId::SETUP)
        : connected
          ? tr(langIndex, TextId::CONNECTED)
          : tr(langIndex, TextId::OFFLINE),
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
        &FreeSans9pt7b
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
        tr(langIndex, TextId::SETUP_ACTIVE),
        tr(langIndex, TextId::HINT_BACK_CANCEL)
      );

      return;
    }

    if (connected) {

      text("NETWORK", 13, 33, MUTED);
      rightText(
        shorten(WiFi.SSID(), 22),
        306,
        33,
        WHITE
      );

      text("IP ADDRESS", 13, 52, MUTED);
      rightText(
        String(WiFi.RSSI()) + " dBm",
        306,
        52,
        MUTED
      );

      centered(
        WiFi.localIP().toString(),
        160,
        68,
        GREEN,
        2
      );

      canvas->drawFastHLine(
        12,
        95,
        296,
        BORDER
      );

      text("WEB LOGIN", 13, 108, MUTED);
      rightText("admin", 306, 108, WHITE);

      text("PASSWORD", 13, 128, MUTED);

      centered(
        accessPassword,
        160,
        142,
        GREEN,
        3
      );

      centered(
        "http://" + WiFi.localIP().toString(),
        160,
        177,
        WHITE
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
        &FreeSans9pt7b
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
      tr(langIndex, TextId::HINT_UP_CONNECT),
      tr(langIndex, TextId::HINT_OK_SETUP),
      tr(langIndex, TextId::HINT_BACK)
    );
  }

  // ==========================================================
  // Settings
  // ==========================================================

  void drawSettings() {

    drawHeader(
      tr(langIndex, TextId::SETTINGS),
      LYRION_VERSION,
      MUTED
    );

    const char *const items[] = {
      tr(langIndex, TextId::THEME),
      tr(langIndex, TextId::BRIGHTNESS),
      tr(langIndex, TextId::FOOTER_HINTS),
      tr(langIndex, TextId::LANGUAGE),
      tr(langIndex, TextId::POST_RUN_FAN),
      tr(langIndex, TextId::DEVICE_INFO),
      tr(langIndex, TextId::UPDATE_FIRMWARE),
      tr(langIndex, TextId::INIT_STORAGE),
      tr(langIndex, TextId::RESET_CALIBRATION)
    };

    for (int i = 0; i < 9; i++) {

      String value;
      if (i == 0) value = themeName(themeIndex);
      else if (i == 1) value = String(brightness) + "%";
      else if (i == 2) value = showHints ? tr(langIndex, TextId::ON) : tr(langIndex, TextId::OFF);
      else if (i == 3) value = langCode(langIndex);
      else if (i == 4) value = postRunCoolTo60 ? "<60C" : tr(langIndex, TextId::OFF);

      drawRow(
        items[i],
        26 + i * 20,
        subCursor == i,
        value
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
        tr(langIndex, TextId::HINT_OK_RESET),
        tr(langIndex, TextId::HINT_BACK_CANCEL)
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
        tr(langIndex, TextId::HINT_OK_ERASE),
        tr(langIndex, TextId::HINT_BACK_CANCEL)
      );

    } else {

      if (millis() >= messageUntil) {
        centered(
          "Lyrion",
          160,
          196,
          GREEN
        );

        centered(
          "Reflow Control",
          160,
          207,
          MUTED
        );
      }

      drawFooter(
        tr(langIndex, TextId::HINT_NAV),
        (subCursor <= 4)
          ? tr(langIndex, TextId::HINT_CYCLE)
          : tr(langIndex, TextId::HINT_SELECT),
        tr(langIndex, TextId::HINT_BACK)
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
      tr(langIndex, TextId::DEVICE_INFO),
      tr(langIndex, TextId::SYSTEM),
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
      tr(langIndex, TextId::SYSTEM_INFO),
      tr(langIndex, TextId::HINT_BACK)
    );
  }

  // ==========================================================
  // Firmware information
  // ==========================================================

  void drawFirmware() {

    drawHeader(
      tr(langIndex, TextId::FIRMWARE),
      "USB",
      GREEN
    );

    fontCentered(
      "Lyrion Reflow",
      160,
      63,
      WHITE,
      &FreeSans12pt7b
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
      "OTA updates available via web UI.",
      160,
      175,
      GREEN
    );

    centered(
      "Upload .bin under /api/update.",
      160,
      195,
      MUTED
    );

    drawFooter(
      "",
      tr(langIndex, TextId::USB_UPDATE),
      tr(langIndex, TextId::HINT_BACK)
    );
  }
};