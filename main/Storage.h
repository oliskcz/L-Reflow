#pragma once

#include "Config.h"
#include "Profiles.h"

#include <Preferences.h>
#include <LittleFS.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

class Storage {
public:
  struct FsLock {
    SemaphoreHandle_t mtx;
    explicit FsLock(SemaphoreHandle_t m) : mtx(m) {
      if (mtx) xSemaphoreTakeRecursive(mtx, portMAX_DELAY);
    }
    ~FsLock() {
      if (mtx) xSemaphoreGiveRecursive(mtx);
    }
  };

  mutable SemaphoreHandle_t fsMutex = nullptr;
  volatile uint8_t activeStreams = 0;

  Preferences prefs;

  bool filesystemReady = false;
  bool logging = false;

  float offset = 0;
  int savedSetpoint = 100;
  int stockMin = STOCK_DEFAULT_MIN;

  uint8_t savedProfile = 0;

  bool wifiEnabled = false;
  uint8_t themeIndex = 0;
  bool showHints = true;
  uint8_t brightness = 100;
  uint8_t langIndex = 0;
  bool postRunCoolTo60 = true;

  uint32_t sequence = 0;

  String currentLog;

  void begin() {
    if (!fsMutex) {
      fsMutex = xSemaphoreCreateRecursiveMutex();
    }

    prefs.begin("lyrion", false);

    offset = prefs.getFloat("cal", 0);

    if (!isfinite(offset) || fabsf(offset) > 50) {
      offset = 0;
    }

    stockMin = constrain(
      prefs.getShort("smin", STOCK_DEFAULT_MIN),
      STOCK_MIN,
      STOCK_MAX_MIN_LIMIT
    );

    savedSetpoint = constrain(
      prefs.getShort("sp", 100),
      stockMin,
      STOCK_MAX
    );

    savedProfile = prefs.getUChar("profile", 0);

    wifiEnabled = prefs.getBool("wifi", false);
    themeIndex = prefs.getUChar("theme", 0) % 5;
    showHints = prefs.getBool("hints", true);
    brightness = constrain((int)prefs.getUChar("bright", 100), 25, 100);
    langIndex = prefs.getUChar("lang", 0) % 5;
    postRunCoolTo60 = prefs.getBool("postCool", true);

    sequence = prefs.getUInt("logSeq", 0);

    // Mount the onboard flash filesystem, formatting it
    // automatically the first time so profiles and session
    // logs can be stored without a manual setup step.
    FsLock lock(fsMutex);
    filesystemReady = LittleFS.begin(true);

    if (filesystemReady) {
      LittleFS.mkdir("/logs");
    }
  }

  bool initializeFilesystem() {
    FsLock lock(fsMutex);

    if (logging || activeStreams > 0) return false;

    LittleFS.end();
    filesystemReady = false;

    if (!LittleFS.format()) {
      return false;
    }

    filesystemReady = LittleFS.begin(false);

    if (filesystemReady) {
      LittleFS.mkdir("/logs");
    }

    return filesystemReady;
  }

  void saveOffset(float value) {
    offset = value;
    prefs.putFloat("cal", value);
  }

  void saveSetpoint(int value) {
    savedSetpoint = constrain(value, stockMin, STOCK_MAX);
    prefs.putShort("sp", savedSetpoint);
  }

  void saveStockMin(int value) {
    stockMin = constrain(value, STOCK_MIN, STOCK_MAX_MIN_LIMIT);
    prefs.putShort("smin", stockMin);
  }

  void saveProfileIndex(uint8_t index) {
    savedProfile = index;
    prefs.putUChar("profile", index);
  }

  void setWifiEnabled(bool enabled) {
    wifiEnabled = enabled;
    prefs.putBool("wifi", enabled);
  }

  void saveTheme(uint8_t index) {
    themeIndex = index % 5;
    prefs.putUChar("theme", themeIndex);
  }

  void setShowHints(bool enabled) {
    showHints = enabled;
    prefs.putBool("hints", enabled);
  }

  void setBrightness(uint8_t pct) {
    brightness = constrain((int)pct, 25, 100);
    prefs.putUChar("bright", brightness);
  }

  void setLang(uint8_t index) {
    langIndex = index % 5;
    prefs.putUChar("lang", langIndex);
  }

  void setPostRunCoolTo60(bool enabled) {
    postRunCoolTo60 = enabled;
    prefs.putBool("postCool", enabled);
  }

  bool saveProfiles(const ProfileManager &profiles) {
    FsLock lock(fsMutex);

    if (!filesystemReady) return false;

    JsonDocument doc;

    JsonArray list =
      doc["profiles"].to<JsonArray>();

    for (
      int i = profiles.factoryCount;
      i < profiles.count;
      i++
    ) {
      JsonObject obj = list.add<JsonObject>();

      profiles.toJson(profiles.items[i], obj);
    }

    if (doc.overflowed()) return false;

    File file = LittleFS.open("/profiles.tmp", "w");

    if (!file) return false;

    size_t expected = measureJson(doc);
    size_t written = serializeJson(doc, file);

    file.close();

    if (written != expected) {
      LittleFS.remove("/profiles.tmp");
      return false;
    }

    LittleFS.remove("/profiles.bak");

    if (LittleFS.exists("/profiles.json")) {
      if (
        !LittleFS.rename(
          "/profiles.json",
          "/profiles.bak"
        )
      ) {
        return false;
      }
    }

    if (
      !LittleFS.rename(
        "/profiles.tmp",
        "/profiles.json"
      )
    ) {
      LittleFS.rename(
        "/profiles.bak",
        "/profiles.json"
      );

      return false;
    }

    return true;
  }

  void loadProfiles(ProfileManager &profiles) {
    FsLock lock(fsMutex);

    if (!filesystemReady) return;

    const char* paths[] = {
      "/profiles.json",
      "/profiles.bak"
    };

    for (const char* path : paths) {
      if (!LittleFS.exists(path)) continue;

      File file = LittleFS.open(path, "r");

      if (!file) continue;

      JsonDocument doc;

      DeserializationError error =
        deserializeJson(doc, file);

      file.close();

      if (error) continue;

      JsonArrayConst list =
        doc["profiles"].as<JsonArrayConst>();

      if (list.isNull()) continue;

      for (JsonObjectConst obj : list) {
        if (profiles.count >= MAX_PROFILES) break;

        Profile profile;

        if (profiles.fromJson(obj, profile)) {
          profiles.items[profiles.count++] = profile;
        }
      }

      return;
    }
  }

  bool beginLog(
    const char* mode,
    const char* profile,
    bool simulated
  ) {
    FsLock lock(fsMutex);

    if (!filesystemReady) return false;

    endLog("REPLACED");

    uint32_t next = sequence + 1;

    String path = makeLogPath(next);

    logFile = LittleFS.open(path, "w");

    if (!logFile) return false;

    sequence = next;
    prefs.putUInt("logSeq", sequence);

    if (sequence > MAX_LOGS) {
      LittleFS.remove(makeLogPath(sequence - MAX_LOGS));
    }

    currentLog = path;
    logging = true;

    logFile.printf("# firmware=%s\n", LYRION_VERSION);
    logFile.printf("# mode=%s\n", mode);
    logFile.printf("# profile=%s\n", profile);

    logFile.printf(
      "# simulated=%s\n",
      simulated ? "true" : "false"
    );

    logFile.println(
      "elapsed_ms,raw_c,filtered_c,measured_c,"
      "target_c,rate_c_s,fan1_pct,fan2_pct,stage"
    );

    logFile.flush();

    return true;
  }

  void appendLog(
    uint32_t elapsed,
    float raw,
    float filtered,
    float measured,
    float target,
    float rate,
    uint8_t fan1,
    uint8_t fan2,
    const char* stage
  ) {
    FsLock lock(fsMutex);

    if (!logging || !logFile) return;

    size_t written = logFile.printf(
      "%lu,%.2f,%.2f,%.2f,%.2f,%.3f,%u,%u,%s\n",
      (unsigned long)elapsed,
      raw,
      filtered,
      measured,
      target,
      rate,
      fan1,
      fan2,
      stage
    );

    if (written == 0) {
      endLog("STORAGE_ERROR");
      return;
    }

    if (millis() - lastFlush >= 10000) {
      lastFlush = millis();
      logFile.flush();
    }
  }

  void endLog(const char* reason) {
    FsLock lock(fsMutex);

    if (!logging) return;

    if (logFile) {
      logFile.printf("# end=%s\n", reason);
      logFile.flush();
      logFile.close();
    }

    logging = false;
  }

  String makeLogPath(uint32_t id) const {
    return "/logs/session_" + String(id) + ".csv";
  }

  bool exists(const char* path) const {
    FsLock lock(fsMutex);

    if (!filesystemReady) return false;

    return LittleFS.exists(path);
  }

  bool isActiveLog(const String &path) const {
    FsLock lock(fsMutex);

    return logging && path == currentLog;
  }

  uint32_t getSequence() const {
    FsLock lock(fsMutex);

    return sequence;
  }

  size_t freeBytes() const {
    FsLock lock(fsMutex);

    if (!filesystemReady) return 0;

    return LittleFS.totalBytes() -
           LittleFS.usedBytes();
  }

private:
  File logFile;
  uint32_t lastFlush = 0;
};