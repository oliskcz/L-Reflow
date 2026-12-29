#pragma once

#include "Config.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <math.h>
#include <string.h>

// ============================================================
// LYRION REFLOW
// Profile management
//
// Supports:
// - Reflow profiles
// - Bake profiles
// - Device Test profiles
// - Preheater targets
// - Dual fan settings
// - JSON import/export
// - Linear interpolation
// - Step-based temperature profiles
// ============================================================


// ============================================================
// PROFILE POINT
// ============================================================

struct ProfilePoint {

  uint32_t timeS;
  float tempC;

  uint8_t fan1;
  uint8_t fan2;

  // ----------------------------------------------------------
  // Constructor
  // ----------------------------------------------------------

  constexpr ProfilePoint(
    uint32_t time = 0,
    float temperature = 0.0f,
    uint8_t fanOne = 0,
    uint8_t fanTwo = 0
  )
    : timeS(time),
      tempC(temperature),
      fan1(fanOne),
      fan2(fanTwo)
  {
  }

  // ----------------------------------------------------------
  // Set point values
  // ----------------------------------------------------------

  void set(
    uint32_t time,
    float temperature,
    uint8_t fanOne = 0,
    uint8_t fanTwo = 0
  ) {

    timeS = time;
    tempC = temperature;

    fan1 = fanOne;
    fan2 = fanTwo;
  }

  // ----------------------------------------------------------
  // Clear point
  // ----------------------------------------------------------

  void reset() {

    timeS = 0;
    tempC = 0.0f;

    fan1 = 0;
    fan2 = 0;
  }
};


// ============================================================
// PROFILE
// ============================================================

struct Profile {

  // ----------------------------------------------------------
  // Identification
  // ----------------------------------------------------------

  char name[33];
  char alloy[33];

  Mode mode;

  // ----------------------------------------------------------
  // Thermal parameters
  // ----------------------------------------------------------

  float liquidus;

  uint32_t preheatEnd;
  uint32_t soakEnd;
  uint32_t reflowEnd;

  // ----------------------------------------------------------
  // Profile points
  // ----------------------------------------------------------

  uint8_t count;

  ProfilePoint points[MAX_POINTS];

  // ----------------------------------------------------------
  // Constructor
  // ----------------------------------------------------------

  Profile()
    : mode(Mode::REFLOW),
      liquidus(0.0f),
      preheatEnd(0),
      soakEnd(0),
      reflowEnd(0),
      count(0)
  {

    memset(name, 0, sizeof(name));
    memset(alloy, 0, sizeof(alloy));
  }

  // ----------------------------------------------------------
  // Reset profile
  //
  // Avoids assigning Profile{} directly.
  // ----------------------------------------------------------

  void reset() {

    memset(name, 0, sizeof(name));
    memset(alloy, 0, sizeof(alloy));

    mode = Mode::REFLOW;

    liquidus = 0.0f;

    preheatEnd = 0;
    soakEnd = 0;
    reflowEnd = 0;

    count = 0;

    for (int i = 0; i < MAX_POINTS; i++) {

      points[i].reset();
    }
  }

  // ----------------------------------------------------------
  // Set profile name
  // ----------------------------------------------------------

  void setName(const char *value) {

    if (value == nullptr) {

      name[0] = '\0';
      return;
    }

    strlcpy(
      name,
      value,
      sizeof(name)
    );
  }

  // ----------------------------------------------------------
  // Set alloy name
  // ----------------------------------------------------------

  void setAlloy(const char *value) {

    if (value == nullptr) {

      alloy[0] = '\0';
      return;
    }

    strlcpy(
      alloy,
      value,
      sizeof(alloy)
    );
  }

  // ----------------------------------------------------------
  // Add profile point
  // ----------------------------------------------------------

  bool addPoint(
    uint32_t time,
    float temperature,
    uint8_t fanOne = 0,
    uint8_t fanTwo = 0
  ) {

    if (count >= MAX_POINTS) {

      return false;
    }

    if (time > MAX_DURATION_S) {

      return false;
    }

    if (
      !isfinite(temperature) ||
      temperature < 0.0f ||
      temperature > 400.0f
    ) {

      return false;
    }

    if (fanOne > 100 || fanTwo > 100) {

      return false;
    }

    if (count == 0 && time != 0) {

      return false;
    }

    if (
      count > 0 &&
      time <= points[count - 1].timeS
    ) {

      return false;
    }

    points[count].set(
      time,
      temperature,
      fanOne,
      fanTwo
    );

    count++;

    return true;
  }

  // ----------------------------------------------------------
  // Total profile duration in seconds
  // ----------------------------------------------------------

  uint32_t duration() const {

    if (count == 0 || count > MAX_POINTS) {

      return 0;
    }

    return points[count - 1].timeS;
  }

  // ----------------------------------------------------------
  // Maximum profile temperature
  // ----------------------------------------------------------

  float peak() const {

    if (count == 0 || count > MAX_POINTS) {

      return 0.0f;
    }

    float result = points[0].tempC;

    for (int i = 1; i < count; i++) {

      if (points[i].tempC > result) {

        result = points[i].tempC;
      }
    }

    return result;
  }

  // ----------------------------------------------------------
  // Minimum profile temperature
  // ----------------------------------------------------------

  float minimum() const {

    if (count == 0 || count > MAX_POINTS) {

      return 0.0f;
    }

    float result = points[0].tempC;

    for (int i = 1; i < count; i++) {

      if (points[i].tempC < result) {

        result = points[i].tempC;
      }
    }

    return result;
  }

  // ----------------------------------------------------------
  // Target temperature at elapsed time
  //
  // Reflow:
  //   Linear interpolation between points.
  //
  // Bake / Device Test / Preheater:
  //   Hold temperature until next point.
  // ----------------------------------------------------------

  float targetAt(float seconds) const {

    if (
      count == 0 ||
      count > MAX_POINTS ||
      !isfinite(seconds)
    ) {

      return NAN;
    }

    if (seconds <= 0.0f) {

      return points[0].tempC;
    }

    if (seconds >= duration()) {

      return points[count - 1].tempC;
    }

    for (int i = 1; i < count; i++) {

      const ProfilePoint &previous =
        points[i - 1];

      const ProfilePoint &next =
        points[i];

      if (seconds < next.timeS) {

        // Step-based profile

        if (mode != Mode::REFLOW) {

          return previous.tempC;
        }

        // Linear reflow interpolation

        if (next.timeS <= previous.timeS) {

          return next.tempC;
        }

        float interval =
          (float)(next.timeS - previous.timeS);

        float fraction =
          (seconds - previous.timeS) /
          interval;

        fraction = constrain(
          fraction,
          0.0f,
          1.0f
        );

        return previous.tempC +
          fraction *
          (next.tempC - previous.tempC);
      }
    }

    return points[count - 1].tempC;
  }

  // ----------------------------------------------------------
  // Current profile point index
  // ----------------------------------------------------------

  uint8_t pointAt(uint32_t seconds) const {

    if (count == 0 || count > MAX_POINTS) {

      return 0;
    }

    uint8_t result = 0;

    for (int i = 1; i < count; i++) {

      if (seconds < points[i].timeS) {

        break;
      }

      result = (uint8_t)i;
    }

    return result;
  }

  // ----------------------------------------------------------
  // Requested fan 1 output
  // ----------------------------------------------------------

  uint8_t fan1At(uint32_t seconds) const {

    if (count == 0 || count > MAX_POINTS) {

      return 0;
    }

    return points[pointAt(seconds)].fan1;
  }

  // ----------------------------------------------------------
  // Requested fan 2 output
  // ----------------------------------------------------------

  uint8_t fan2At(uint32_t seconds) const {

    if (count == 0 || count > MAX_POINTS) {

      return 0;
    }

    return points[pointAt(seconds)].fan2;
  }

  // ----------------------------------------------------------
  // Current stage
  // ----------------------------------------------------------

  const char *stageAt(uint32_t seconds) const {

    switch (mode) {

      case Mode::BAKE:
        return "HOLD";

      case Mode::PREHEATER:
        return "HOLD";

      case Mode::DEVICE_TEST:
        return "STEP";

      case Mode::GRAPH:
        return "MONITOR";

      case Mode::CHARACTERIZE:
        return "MEASURE";

      case Mode::REFLOW:
      default:
        break;
    }

    if (seconds < preheatEnd) {

      return "PREHEAT";
    }

    if (seconds < soakEnd) {

      return "SOAK";
    }

    if (seconds < reflowEnd) {

      return "REFLOW";
    }

    return "COOL";
  }
};


// ============================================================
// PROFILE MANAGER
// ============================================================

class ProfileManager {

public:
  struct Lock {
    SemaphoreHandle_t mtx;
    explicit Lock(SemaphoreHandle_t m) : mtx(m) {
      if (mtx) xSemaphoreTakeRecursive(mtx, portMAX_DELAY);
    }
    ~Lock() {
      if (mtx) xSemaphoreGiveRecursive(mtx);
    }
  };

  mutable SemaphoreHandle_t mutex = nullptr;

  Profile items[MAX_PROFILES];

  uint8_t count = 0;

  uint8_t factoryCount = 0;

  // ----------------------------------------------------------
  // Initialize factory profiles
  // ----------------------------------------------------------

  void begin() {
    if (!mutex) {
      mutex = xSemaphoreCreateRecursiveMutex();
    }

    Lock lock(mutex);

    count = 0;
    factoryCount = 0;

    addReflowDefaults();

    addBakeDefault();

    addTestDefault();

    factoryCount = count;
  }

  // ----------------------------------------------------------
  // Find first profile of selected mode
  // ----------------------------------------------------------

  int first(Mode mode) const {

    for (int i = 0; i < count; i++) {

      if (items[i].mode == mode) {

        return i;
      }
    }

    return -1;
  }

  // ----------------------------------------------------------
  // Find next or previous profile
  // ----------------------------------------------------------

  int next(
    int current,
    Mode mode,
    int direction
  ) const {

    if (count == 0) {

      return -1;
    }

    if (current < 0 || current >= count) {

      return first(mode);
    }

    if (direction == 0) {

      if (items[current].mode == mode) {

        return current;
      }

      return first(mode);
    }

    int step = direction > 0 ? 1 : -1;

    int index = current;

    for (int i = 0; i < count; i++) {

      index += step;

      if (index < 0) {

        index = count - 1;
      }

      if (index >= count) {

        index = 0;
      }

      if (items[index].mode == mode) {

        return index;
      }
    }

    return -1;
  }

  // ----------------------------------------------------------
  // Check factory profile
  // ----------------------------------------------------------

  bool isFactory(int index) const {

    return index >= 0 &&
           index < factoryCount;
  }

  // ----------------------------------------------------------
  // Check profile index
  // ----------------------------------------------------------

  bool validIndex(int index) const {

    return index >= 0 &&
           index < count;
  }

  // ----------------------------------------------------------
  // Remaining profile capacity
  // ----------------------------------------------------------

  int remaining() const {

    return MAX_PROFILES - count;
  }

  // ----------------------------------------------------------
  // Validate profile
  // ----------------------------------------------------------

  bool validate(const Profile &p) const {

    // Name must be terminated and non-empty

    if (
      p.name[0] == '\0' ||
      memchr(
        p.name,
        '\0',
        sizeof(p.name)
      ) == nullptr
    ) {

      return false;
    }

    if (
      memchr(
        p.alloy,
        '\0',
        sizeof(p.alloy)
      ) == nullptr
    ) {

      return false;
    }

    // Only user-editable profile types

    if (
      p.mode != Mode::REFLOW &&
      p.mode != Mode::BAKE &&
      p.mode != Mode::DEVICE_TEST
    ) {

      return false;
    }

    // Point count

    if (
      p.count < 2 ||
      p.count > MAX_POINTS
    ) {

      return false;
    }

    // First point must start at zero

    if (p.points[0].timeS != 0) {

      return false;
    }

    // Validate every point

    for (int i = 0; i < p.count; i++) {

      const ProfilePoint &point =
        p.points[i];

      if (
        !isfinite(point.tempC) ||
        point.tempC < 0.0f ||
        point.tempC > 400.0f
      ) {

        return false;
      }

      if (point.timeS > MAX_DURATION_S) {

        return false;
      }

      if (
        point.fan1 > 100 ||
        point.fan2 > 100
      ) {

        return false;
      }

      if (
        i > 0 &&
        point.timeS <= p.points[i - 1].timeS
      ) {

        return false;
      }
    }

    // Duration

    if (
      p.duration() == 0 ||
      p.duration() > MAX_DURATION_S
    ) {

      return false;
    }

    // Liquidus must always be finite

    if (!isfinite(p.liquidus)) {

      return false;
    }

    // Reflow-specific validation

    if (p.mode == Mode::REFLOW) {

      if (
        p.liquidus <= 0.0f ||
        p.liquidus > p.peak()
      ) {

        return false;
      }

      if (
        p.preheatEnd == 0 ||
        p.preheatEnd >= p.soakEnd ||
        p.soakEnd >= p.reflowEnd ||
        p.reflowEnd >= p.duration()
      ) {

        return false;
      }
    }

    return true;
  }

  // ----------------------------------------------------------
  // Export profile to JSON
  //
  // Compatible with ArduinoJson 7.x
  // ----------------------------------------------------------

  void toJson(
    const Profile &p,
    JsonObject obj
  ) const {

    obj["name"] = p.name;

    obj["alloy"] = p.alloy;

    obj["mode"] = (uint8_t)p.mode;

    obj["liquidus"] = p.liquidus;

    obj["preheatEnd"] = p.preheatEnd;

    obj["soakEnd"] = p.soakEnd;

    obj["reflowEnd"] = p.reflowEnd;

    JsonArray points =
      obj["points"].to<JsonArray>();

    for (
      int i = 0;
      i < p.count && i < MAX_POINTS;
      i++
    ) {

      const ProfilePoint &source =
        p.points[i];

      JsonArray point =
        points.add<JsonArray>();

      point.add(source.timeS);

      point.add(source.tempC);

      point.add(source.fan1);

      point.add(source.fan2);
    }
  }

  // ----------------------------------------------------------
  // Import profile from JSON
  //
  // Parse into a separate object first.
  // Invalid JSON does not overwrite the destination.
  // ----------------------------------------------------------

  bool fromJson(
    JsonObjectConst obj,
    Profile &p
  ) const {

    if (obj.isNull()) {

      return false;
    }

    Profile parsed;

    // --------------------------------------------------------
    // Profile name
    // --------------------------------------------------------

    if (!obj["name"].is<const char *>()) {

      return false;
    }

    const char *name =
      obj["name"].as<const char *>();

    if (
      name == nullptr ||
      strlen(name) == 0 ||
      strlen(name) >= sizeof(parsed.name)
    ) {

      return false;
    }

    parsed.setName(name);

    // --------------------------------------------------------
    // Alloy
    // --------------------------------------------------------

    if (!obj["alloy"].isNull()) {

      if (!obj["alloy"].is<const char *>()) {

        return false;
      }

      const char *alloy =
        obj["alloy"].as<const char *>();

      if (
        alloy == nullptr ||
        strlen(alloy) >= sizeof(parsed.alloy)
      ) {

        return false;
      }

      parsed.setAlloy(alloy);
    }

    // --------------------------------------------------------
    // Mode
    // --------------------------------------------------------

    if (!obj["mode"].is<int>()) {

      return false;
    }

    int mode = obj["mode"].as<int>();

    if (
      mode != (int)Mode::REFLOW &&
      mode != (int)Mode::BAKE &&
      mode != (int)Mode::DEVICE_TEST
    ) {

      return false;
    }

    parsed.mode = (Mode)mode;

    // --------------------------------------------------------
    // Liquidus
    // --------------------------------------------------------

    if (!obj["liquidus"].isNull()) {

      if (!obj["liquidus"].is<float>()) {

        return false;
      }

      parsed.liquidus =
        obj["liquidus"].as<float>();
    }

    // --------------------------------------------------------
    // Stage boundaries
    // --------------------------------------------------------

    if (!obj["preheatEnd"].isNull()) {

      if (!obj["preheatEnd"].is<uint32_t>()) {

        return false;
      }

      parsed.preheatEnd =
        obj["preheatEnd"].as<uint32_t>();
    }

    if (!obj["soakEnd"].isNull()) {

      if (!obj["soakEnd"].is<uint32_t>()) {

        return false;
      }

      parsed.soakEnd =
        obj["soakEnd"].as<uint32_t>();
    }

    if (!obj["reflowEnd"].isNull()) {

      if (!obj["reflowEnd"].is<uint32_t>()) {

        return false;
      }

      parsed.reflowEnd =
        obj["reflowEnd"].as<uint32_t>();
    }

    // --------------------------------------------------------
    // Profile points
    // --------------------------------------------------------

    if (!obj["points"].is<JsonArrayConst>()) {

      return false;
    }

    JsonArrayConst points =
      obj["points"].as<JsonArrayConst>();

    if (
      points.size() < 2 ||
      points.size() > MAX_POINTS
    ) {

      return false;
    }

    for (JsonVariantConst entry : points) {

      if (!entry.is<JsonArrayConst>()) {

        return false;
      }

      JsonArrayConst row =
        entry.as<JsonArrayConst>();

      // Supported formats:
      //
      // [time, temperature]
      // [time, temperature, fan1]
      // [time, temperature, fan1, fan2]

      if (
        row.size() < 2 ||
        row.size() > 4
      ) {

        return false;
      }

      if (!row[0].is<uint32_t>()) {

        return false;
      }

      if (!row[1].is<float>()) {

        return false;
      }

      uint32_t time =
        row[0].as<uint32_t>();

      float temperature =
        row[1].as<float>();

      int fanOne = 0;
      int fanTwo = 0;

      if (row.size() >= 3) {

        if (!row[2].is<int>()) {

          return false;
        }

        fanOne = row[2].as<int>();
      }

      if (row.size() >= 4) {

        if (!row[3].is<int>()) {

          return false;
        }

        fanTwo = row[3].as<int>();
      }

      if (
        fanOne < 0 ||
        fanOne > 100 ||
        fanTwo < 0 ||
        fanTwo > 100
      ) {

        return false;
      }

      bool added = parsed.addPoint(
        time,
        temperature,
        (uint8_t)fanOne,
        (uint8_t)fanTwo
      );

      if (!added) {

        return false;
      }
    }

    // --------------------------------------------------------
    // Final validation
    // --------------------------------------------------------

    if (!validate(parsed)) {

      return false;
    }

    // Copy only after successful validation.
    // No anonymous Profile{} temporary.

    p = parsed;

    return true;
  }


private:

  // ==========================================================
  // FACTORY PROFILE ALLOCATION
  // ==========================================================

  Profile *createFactoryProfile(
    const char *name,
    const char *alloy,
    Mode mode
  ) {

    if (count >= MAX_PROFILES) {

      return nullptr;
    }

    Profile &profile = items[count];

    profile.reset();

    profile.setName(name);

    profile.setAlloy(alloy);

    profile.mode = mode;

    return &profile;
  }

  // ----------------------------------------------------------
  // Validate and register factory profile
  // ----------------------------------------------------------

  bool commitFactoryProfile(Profile *profile) {

    if (
      profile == nullptr ||
      count >= MAX_PROFILES
    ) {

      return false;
    }

    if (!validate(*profile)) {

      profile->reset();

      return false;
    }

    count++;

    return true;
  }


  // ==========================================================
  // FACTORY REFLOW PROFILES
  // ==========================================================

  void addReflowDefaults() {

    addSn63Pb37();

    addSAC305();

    addSn42Bi58();

    addChipQuikTS391LT50();
  }


  // ==========================================================
  // PROFILE 1
  // Sn63/Pb37
  //
  // Leaded solder
  // Liquidus: 183 C
  // Peak:     235 C
  // Duration: 1040 seconds (exponential cool tail tuned to fan tau)
  // ==========================================================

  void addSn63Pb37() {

    Profile *p = createFactoryProfile(
      "Sn63/Pb37",
      "Sn63/Pb37",
      Mode::REFLOW
    );

    if (p == nullptr) {

      return;
    }

    p->liquidus = 183.0f;

    p->preheatEnd = 70;

    p->soakEnd = 160;

    p->reflowEnd = 380;

    //         Time    Temp    Fan1  Fan2

    p->addPoint(0,      30,      0,    0);
    p->addPoint(60,     90,      0,    0);
    p->addPoint(70,    100,      0,    0);
    p->addPoint(80,    110,      0,    0);

    p->addPoint(150,   140,      0,    0);
    p->addPoint(160,   150,      0,    0);
    p->addPoint(170,   160,      0,    0);

    p->addPoint(190,   183,      0,    0);

    p->addPoint(240,   230,      0,    0);
    p->addPoint(250,   235,      0,    0);
    p->addPoint(260,   230,      0,    0);

    p->addPoint(380,   183,      0,    0);
    p->addPoint(580,   115,      0,    0);
    p->addPoint(1040,   60,      0,    0);

    commitFactoryProfile(p);
  }


  // ==========================================================
  // PROFILE 2
  // SAC305
  //
  // Lead-free solder
  // Liquidus: 217 C
  // Peak:     249 C
  // Duration: 1100 seconds (exponential cool tail tuned to fan tau)
  // ==========================================================

  void addSAC305() {

    Profile *p = createFactoryProfile(
      "SAC305",
      "Sn96.5/Ag3.0/Cu0.5",
      Mode::REFLOW
    );

    if (p == nullptr) {

      return;
    }

    p->liquidus = 217.0f;

    p->preheatEnd = 110;

    p->soakEnd = 200;

    p->reflowEnd = 370;

    //         Time    Temp    Fan1  Fan2

    p->addPoint(0,      30,      0,    0);

    p->addPoint(110,   150,      0,    0);

    p->addPoint(200,   175,      0,    0);

    p->addPoint(240,   217,      0,    0);

    p->addPoint(290,   249,      0,    0);

    p->addPoint(370,   217,      0,    0);

    p->addPoint(620,   120,      0,    0);

    p->addPoint(1100,   60,      0,    0);

    commitFactoryProfile(p);
  }


  // ==========================================================
  // PROFILE 3
  // Sn42/Bi58
  //
  // Low temperature solder
  // Liquidus: 138 C
  // Peak:     165 C
  // Duration: 850 seconds (exponential cool tail tuned to fan tau)
  // ==========================================================

  void addSn42Bi58() {

    Profile *p = createFactoryProfile(
      "Sn42/Bi58",
      "Sn42/Bi58",
      Mode::REFLOW
    );

    if (p == nullptr) {

      return;
    }

    p->liquidus = 138.0f;

    p->preheatEnd = 90;

    p->soakEnd = 180;

    p->reflowEnd = 320;

    //         Time    Temp    Fan1  Fan2

    p->addPoint(0,      30,      0,    0);

    p->addPoint(90,     90,      0,    0);

    p->addPoint(180,   130,      0,    0);

    p->addPoint(210,   138,      0,    0);

    p->addPoint(240,   165,      0,    0);

    p->addPoint(320,   138,      0,    0);

    p->addPoint(510,    95,      0,    0);

    p->addPoint(850,    60,      0,    0);

    commitFactoryProfile(p);
  }


  // ==========================================================
  // PROFILE 4
  // ChipQuik TS391LT50
  //
  // Low-temperature no-clean paste (ROL0, T4, 50g)
  // Alloy:    Sn42/Bi57.6/Ag0.4
  // Liquidus: 138 C
  // Peak:     165 C (10 s hold, ~120 s TAL)
  // Duration: 860 seconds (exponential cool tail tuned to fan tau)
  // ==========================================================

  void addChipQuikTS391LT50() {

    Profile *p = createFactoryProfile(
      "ChipQuik TS391LT50",
      "Sn42/Bi57.6/Ag0.4 T4",
      Mode::REFLOW
    );

    if (p == nullptr) {

      return;
    }

    p->liquidus = 138.0f;

    p->preheatEnd = 90;

    p->soakEnd = 180;

    p->reflowEnd = 330;

    //         Time    Temp    Fan1  Fan2

    p->addPoint(0,      25,      0,    0);

    p->addPoint(90,     90,      0,    0);

    p->addPoint(180,   130,      0,    0);

    p->addPoint(210,   138,      0,    0);

    p->addPoint(235,   165,      0,    0);

    p->addPoint(245,   165,      0,    0);

    p->addPoint(330,   138,      0,    0);

    p->addPoint(520,    95,      0,    0);

    p->addPoint(860,    60,      0,    0);

    commitFactoryProfile(p);
  }


  // ==========================================================
  // PROFILE 4
  // BAKE
  //
  // Temperature: 60 C
  // Duration:    1 hour
  // ==========================================================

  void addBakeDefault() {

    Profile *p = createFactoryProfile(
      "Example hold",
      "",
      Mode::BAKE
    );

    if (p == nullptr) {

      return;
    }

    p->addPoint(
      0,
      60.0f,
      0,
      0
    );

    p->addPoint(
      3600,
      60.0f,
      0,
      0
    );

    commitFactoryProfile(p);
  }


  // ==========================================================
  // PROFILE 5
  // DEVICE TEST
  //
  // Step 1: 40 C / 120 seconds
  // Step 2: 60 C / 120 seconds
  // Step 3: 80 C / 120 seconds
  // Step 4: 40 C / 120 seconds
  //
  // Total duration: 480 seconds
  // ==========================================================

  void addTestDefault() {

    Profile *p = createFactoryProfile(
      "Example step test",
      "",
      Mode::DEVICE_TEST
    );

    if (p == nullptr) {

      return;
    }

    //         Time    Temp    Fan1  Fan2

    p->addPoint(0,      40,      0,    0);

    p->addPoint(120,    60,      0,    0);

    p->addPoint(240,    80,      0,    0);

    p->addPoint(360,    40,      0,    0);

    p->addPoint(480,    40,      0,    0);

    commitFactoryProfile(p);
  }
};