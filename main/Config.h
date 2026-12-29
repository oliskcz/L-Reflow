#pragma once

#include <Arduino.h>
#include <math.h>

#define LYRION_VERSION "1.1.1"
#define LYRION_DEVICE  "Lyrion S3"

// ============================================================
// DISPLAY
// ============================================================

constexpr uint8_t TFT_CS   = 10;
constexpr uint8_t TFT_DC   = 9;
constexpr uint8_t TFT_RST  = 14;
constexpr uint8_t TFT_MOSI = 11;
constexpr uint8_t TFT_SCK  = 12;
constexpr uint8_t TFT_BL   = 21;
constexpr uint8_t TFT_ROTATION = 3;

constexpr int SCREEN_W = 320;
constexpr int SCREEN_H = 240;

// ============================================================
// BUTTONS
// ============================================================

constexpr uint8_t BTN_BACK = 4;
constexpr uint8_t BTN_UP   = 5;
constexpr uint8_t BTN_OK   = 6;
constexpr uint8_t BTN_DOWN = 7;

constexpr uint32_t DEBOUNCE_MS = 30;
constexpr uint32_t REPEAT_DELAY_MS = 450;
constexpr uint32_t REPEAT_MS = 100;

// ============================================================
// HARDWARE
// ============================================================

constexpr uint8_t TC_ADC = 1;

constexpr int FAN1_PIN = 2;
constexpr int FAN2_PIN = -1;

constexpr int BUZZER_PIN = -1;

constexpr bool FAN_PWM_VALIDATED = true;
constexpr uint32_t FAN_PWM_FREQ_HZ = 100;
constexpr uint8_t FAN_PWM_BITS = 10;
constexpr uint32_t FAN_PWM_MAX = (1UL << FAN_PWM_BITS) - 1UL;

constexpr uint8_t STOCK_SET  = 15;
constexpr uint8_t STOCK_ENT  = 16;
constexpr uint8_t STOCK_UP   = 17;
constexpr uint8_t STOCK_DOWN = 18;

constexpr int STOCK_MIN = 0;
constexpr int STOCK_MAX = 400;
constexpr int STOCK_DEFAULT_MIN = 50;
constexpr int STOCK_MAX_MIN_LIMIT = 150;

constexpr uint32_t STOCK_PRESS_MS = 30;
constexpr uint32_t STOCK_GAP_MS = 50;

// ============================================================
// CLOSED-LOOP CONTROL
// ============================================================

// Minimum delay between automated setpoint moves on the stock
// controller so it can respond without spamming its buttons.
constexpr uint32_t CTRL_INTERVAL_MS = 3500;

// Minimum change worth sending (degrees C) and max jump per
// command so button-pulse bursts stay short.
constexpr int16_t CTRL_MIN_STEP_C = 5;
constexpr int16_t CTRL_MAX_STEP_C = 40;

// Feedforward lookahead along the profile curve (seconds) for
// ramping modes (Reflow) and PID gains mapped to setpoint bias.
// Tuned across low-temp (165 C) and high-temp (235-249 C) logs:
// pure feedforward lookahead + true-error PID eliminates SOAK
// overshoot while hitting peak temperature accurately.
constexpr float CTRL_LOOKAHEAD_S = 15.0f;
constexpr float CTRL_KP = 2.3f;
constexpr float CTRL_KI = 0.060f;
constexpr float CTRL_KI_MAX_BIAS_C = 30.0f;
constexpr float CTRL_KD = 3.0f;

// Proportional PWM fan cooling thresholds with hysteresis
// and kick-start pulse for reliable DC fan startup.
constexpr float FAN_ON_ERROR_C = 2.0f;
constexpr float FAN_OFF_ERROR_C = 1.0f;
constexpr float FAN_FULL_ERROR_C = 6.0f;
constexpr uint8_t FAN_MIN_PCT = 40;
constexpr uint8_t FAN_DEADBAND_PCT = 10;
constexpr uint32_t FAN_KICKSTART_MS = 200;

// Keep fan running after COMPLETE/STOPPED until plate cools
// below this threshold.
constexpr float POST_RUN_COOL_C = 60.0f;

// ============================================================
// TEMPERATURE
// ============================================================

constexpr float DIVIDER_TOP = 10000.0f;
constexpr float DIVIDER_BOTTOM = 15000.0f;

constexpr float TEMP_OFFSET_MV = 500.0f;
constexpr float TEMP_MV_PER_C = 5.0f;
constexpr float ADC_SCALE = 1.02f;

constexpr float FILTER_ALPHA = 0.16f;

constexpr uint8_t ADC_SAMPLES = 32;
constexpr uint32_t SENSOR_INTERVAL_MS = 250;
constexpr uint8_t SENSOR_FAULT_COUNT = 4;

constexpr float SENSOR_MIN_C = -10.0f;
constexpr float SENSOR_MAX_C = 500.0f;

// ============================================================
// STORAGE
// ============================================================

constexpr uint16_t GRAPH_CAPACITY = 600;
constexpr uint8_t MAX_POINTS = 24;
constexpr uint8_t MAX_PROFILES = 16;
constexpr uint8_t MAX_LOGS = 12;

constexpr uint32_t MAX_DURATION_S = 172800UL;

// ============================================================
// COLORS
// ============================================================

constexpr uint16_t rgb565(
  uint8_t r,
  uint8_t g,
  uint8_t b
) {
  return ((r & 0xF8) << 8) |
         ((g & 0xFC) << 3) |
         (b >> 3);
}

namespace Theme {
  constexpr uint16_t BG =
    rgb565(9,12,11);

  constexpr uint16_t PANEL =
    rgb565(16,21,19);

  constexpr uint16_t HEADER =
    rgb565(22,29,26);

  constexpr uint16_t SELECTED =
    rgb565(19,43,32);

  constexpr uint16_t GREEN =
    rgb565(77,224,148);

  constexpr uint16_t WHITE =
    rgb565(235,242,238);

  constexpr uint16_t MUTED =
    rgb565(168,188,178);

  constexpr uint16_t DIM =
    rgb565(127,148,138);

  constexpr uint16_t BORDER =
    rgb565(36,48,42);

  constexpr uint16_t GRID =
    rgb565(28,39,34);

  constexpr uint16_t PURPLE =
    rgb565(179,152,250);

  constexpr uint16_t BLUE =
    rgb565(108,182,247);

  constexpr uint16_t AMBER =
    rgb565(245,176,65);

  constexpr uint16_t RED =
    rgb565(255,107,107);

  constexpr uint16_t HOT_ZONE =
    rgb565(38,28,20);
}

// ============================================================
// APPLICATION STATES
// ============================================================

enum class Screen : uint8_t {
  HOME,
  TOOLS,
  SYSTEM,
  REFLOW,
  BAKE,
  DEVICE_TEST,
  MANUAL,
  PREHEATER,
  GRAPH,
  SIMULATION,
  CALIBRATION,
  OFFSET,
  CHARACTERIZE,
  HISTORY,
  FAN,
  WIFI,
  SETTINGS,
  DEVICE_INFO,
  FIRMWARE,
  STOCK_SYNC,
  STOCK_MIN
};

enum class Mode : uint8_t {
  REFLOW,
  BAKE,
  DEVICE_TEST,
  PREHEATER,
  GRAPH,
  CHARACTERIZE
};

enum class RunState : uint8_t {
  IDLE,
  PREVIEW,
  CONFIRM,
  RUNNING,
  COMPLETE,
  STOPPED,
  FAULT
};

enum class Key : uint8_t {
  NONE,
  UP,
  DOWN,
  OK,
  BACK
};

inline const char* runStateName(RunState s) {
  switch (s) {
    case RunState::IDLE:     return "IDLE";
    case RunState::PREVIEW:  return "PREVIEW";
    case RunState::CONFIRM:  return "CONFIRM";
    case RunState::RUNNING:  return "TRACKING";
    case RunState::COMPLETE: return "COMPLETE";
    case RunState::STOPPED:  return "STOPPED";
    case RunState::FAULT:    return "FAULT";
  }

  return "UNKNOWN";
}

inline const char* modeName(Mode mode) {
  switch (mode) {
    case Mode::REFLOW:       return "REFLOW";
    case Mode::BAKE:         return "BAKE";
    case Mode::DEVICE_TEST:  return "DEVICE TEST";
    case Mode::PREHEATER:    return "PREHEATER";
    case Mode::GRAPH:        return "LIVE GRAPH";
    case Mode::CHARACTERIZE: return "THERMAL TEST";
  }

  return "UNKNOWN";
}

inline void formatTime(
  uint32_t seconds,
  char* out,
  size_t length
) {
  uint32_t hours = seconds / 3600UL;
  uint32_t minutes = (seconds / 60UL) % 60UL;
  uint32_t secs = seconds % 60UL;

  if (hours > 0) {
    snprintf(
      out, length,
      "%02lu:%02lu:%02lu",
      (unsigned long)hours,
      (unsigned long)minutes,
      (unsigned long)secs
    );
  } else {
    snprintf(
      out, length,
      "%02lu:%02lu",
      (unsigned long)minutes,
      (unsigned long)secs
    );
  }
}