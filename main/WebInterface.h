#pragma once

#include "Config.h"
#include "Hardware.h"
#include "Profiles.h"
#include "Runtime.h"
#include "Storage.h"
#include "WebAssets.h"

#include <WiFi.h>
#include <WiFiManager.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>
#include <esp_system.h>
#include <Update.h>

class WebInterface {
public:
  WiFiManager manager;
  WebServer server{80};

  Hardware* hardware = nullptr;
  Runtime* runtime = nullptr;
  Storage* storage = nullptr;
  ProfileManager* profiles = nullptr;

  bool portalActive = false;
  bool serverRunning = false;
  bool routesReady = false;

  String password;
  String address;

  // Over-the-air update state.
  bool updateActive = false;
  bool updateCheckedFirstByte = false;
  String updateError;
  uint32_t rebootAt = 0;

  void begin(
    Hardware &hw,
    Runtime &rt,
    Storage &store,
    ProfileManager &pm
  ) {
    hardware = &hw;
    runtime = &rt;
    storage = &store;
    profiles = &pm;

    password =
      storage->prefs.getString("webPass", "");

    // 8 characters is the minimum for a WPA network and is
    // short enough to type on a phone. Only generate a code
    // when the password is missing or too short, or when it
    // is the old 16-character hex code, so a custom password
    // is never overwritten. The new code is shown on the
    // WiFi screen.
    auto isLegacyHexCode = [](const String &value) {
      if (value.length() != 16) return false;

      for (size_t i = 0; i < value.length(); i++) {
        char c = value[i];

        if (
          !(c >= '0' && c <= '9') &&
          !(c >= 'A' && c <= 'F') &&
          !(c >= 'a' && c <= 'f')
        ) {
          return false;
        }
      }

      return true;
    };

    if (
      password.length() < 8 ||
      isLegacyHexCode(password)
    ) {
      static constexpr char charset[] =
        "abcdefghjkmnpqrstuvwxyz23456789";
      static constexpr uint8_t length = 8;

      char code[length + 1];

      for (uint8_t i = 0; i < length; i++) {
        code[i] =
          charset[esp_random() % (sizeof(charset) - 1)];
      }

      code[length] = '\0';

      password = code;

      storage->prefs.putString(
        "webPass",
        password
      );
    }

    manager.setConfigPortalBlocking(false);
    manager.setConfigPortalTimeout(180);
    manager.setConnectTimeout(15);
    manager.setConnectRetries(1);
    manager.setDebugOutput(false);

    setupRoutes();

    if (storage->wifiEnabled) {
      connectSaved();
    } else {
      WiFi.mode(WIFI_OFF);
    }
  }

  void startPortal() {
    if (
      runtime->running() ||
      hardware->stockBusy ||
      portalActive
    ) {
      return;
    }

    stopServer();

    WiFi.mode(WIFI_AP_STA);

    manager.startConfigPortal(
      "Lyrion-Setup",
      password.c_str()
    );

    portalActive =
      manager.getConfigPortalActive();
  }

  void stopPortal() {
    if (portalActive) {
      manager.stopConfigPortal();
    }

    portalActive = false;

    if (
      storage->wifiEnabled &&
      WiFi.status() == WL_CONNECTED
    ) {
      startServer();
    } else {
      WiFi.mode(WIFI_OFF);
    }
  }

  void connectSaved() {
    if (portalActive) return;

    storage->setWifiEnabled(true);

    WiFi.mode(WIFI_STA);
    WiFi.setHostname("lyrion");
    WiFi.setAutoReconnect(true);

    WiFi.begin();
  }

  void disableWifi() {
    if (portalActive) {
      manager.stopConfigPortal();
      portalActive = false;
    }

    stopServer();

    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);

    storage->setWifiEnabled(false);

    address = "";
  }

  void update() {
    if (portalActive) {
      bool connected = manager.process();

      if (
        connected &&
        WiFi.status() == WL_CONNECTED
      ) {
        manager.stopConfigPortal();

        portalActive = false;

        storage->setWifiEnabled(true);

        WiFi.mode(WIFI_STA);

        startServer();
      } else if (!manager.getConfigPortalActive()) {
        portalActive = false;

        if (WiFi.status() == WL_CONNECTED) {
          startServer();
        } else {
          WiFi.mode(WIFI_OFF);
          address = "";
        }
      }

      return;
    }

    if (WiFi.status() == WL_CONNECTED) {
      if (!serverRunning) startServer();

      address = WiFi.localIP().toString();

      server.handleClient();
    } else {
      address = "";

      if (serverRunning) {
        stopServer();
      }
    }

    // Reboot after a successful OTA even if Wi-Fi drops right after upload.
    if (rebootAt && (int32_t)(millis() - rebootAt) >= 0) {
      ESP.restart();
    }
  }

private:
  bool authorize() {
    if (
      !server.authenticate(
        "admin",
        password.c_str()
      )
    ) {
      // Basic auth is stateless. Digest auth keeps a single
      // server nonce, so the page's parallel requests (status
      // polling, profiles, logs) invalidated each other and
      // made the browser ask for the password again and again.
      server.requestAuthentication(
        BASIC_AUTH,
        "Lyrion"
      );

      return false;
    }

    return true;
  }

  void startServer() {
    if (
      serverRunning ||
      portalActive ||
      WiFi.status() != WL_CONNECTED
    ) {
      return;
    }

    MDNS.begin("lyrion");
    MDNS.addService("http", "tcp", 80);

    server.begin();

    serverRunning = true;

    address = WiFi.localIP().toString();
  }

  void stopServer() {
    if (!serverRunning) return;

    server.stop();
    MDNS.end();

    serverRunning = false;
  }

  void sendJson(JsonDocument &doc) {
    String result;

    serializeJson(doc, result);

    server.sendHeader(
      "Cache-Control",
      "no-store"
    );

    server.send(
      200,
      "application/json",
      result
    );
  }

  void error(int code, const char* message) {
    server.send(code, "text/plain", message);
  }

  bool canEdit() {
    if (
      runtime->running() ||
      hardware->stockBusy
    ) {
      error(409, "Device is busy.");
      return false;
    }

    if (!storage->filesystemReady) {
      error(503, "Initialize storage in Settings.");
      return false;
    }

    return true;
  }

  void setupRoutes() {
    if (routesReady) return;

    routesReady = true;

    server.on("/", HTTP_GET, [this]() {
      if (!authorize()) return;

      // Optional compiled React frontend.
      if (
        storage->filesystemReady &&
        LittleFS.exists("/www/index.html")
      ) {
        File file =
          LittleFS.open("/www/index.html", "r");

        server.streamFile(file, "text/html");
        file.close();
        return;
      }

      server.send_P(
        200,
        "text/html",
        WEB_INDEX
      );
    });

    server.on("/app.js", HTTP_GET, [this]() {
      if (!authorize()) return;

      File file = LittleFS.open("/www/app.js", "r");

      if (!file) {
        error(404, "Application bundle not found.");
        return;
      }

      server.sendHeader("Cache-Control", "public, max-age=300");

      server.streamFile(
        file,
        "application/javascript"
      );

      file.close();
    });

    server.on("/style.css", HTTP_GET, [this]() {
      if (!authorize()) return;

      File file =
        LittleFS.open("/www/style.css", "r");

      if (!file) {
        error(404, "Stylesheet not found.");
        return;
      }

      server.sendHeader("Cache-Control", "public, max-age=300");

      server.streamFile(file, "text/css");
      file.close();
    });

    server.on("/api/status", HTTP_GET, [this]() {
      if (!authorize()) return;

      JsonDocument doc;

      const auto &t = hardware->temperature;

      if (t.valid) {
        doc["temperature"] = t.calibrated;
        doc["raw"] = t.raw;
        doc["filtered"] = t.filtered;
      } else {
        doc["temperature"] = nullptr;
      }

      doc["sensorValid"] = t.valid;
      doc["rate"] = t.rate;

      doc["setpoint"] =
        hardware->estimatedSetpoint;

      doc["stockMin"] =
        hardware->stockMinSetpoint;

      doc["setpointVerified"] =
        hardware->stockKnown;

      doc["fan1"] = hardware->fanPercent[0];
      doc["fan2"] = hardware->fanPercent[1];

      doc["mode"] = modeName(runtime->mode);
      doc["state"] = runStateName(runtime->state);

      doc["simulated"] = runtime->simulated;

      doc["elapsedMs"] = runtime->elapsedMs;
      doc["talMs"] = runtime->liquidusMs;

      if (isfinite(runtime->target)) {
        doc["target"] = runtime->target;
      } else {
        doc["target"] = nullptr;
      }

      if (isfinite(runtime->current)) {
        doc["sessionTemperature"] =
          runtime->current;
      } else {
        doc["sessionTemperature"] = nullptr;
      }

      doc["storage"] = storage->filesystemReady;
      doc["freeBytes"] = storage->freeBytes();
      doc["theme"] = storage->themeIndex;
      doc["lang"] = storage->langIndex;
      doc["closedLoop"] = runtime->closedLoopEnabled;

      doc["version"] = LYRION_VERSION;

      sendJson(doc);
    });

    server.on("/api/profiles", HTTP_GET, [this]() {
      if (!authorize()) return;

      JsonDocument doc;

      JsonArray list = doc.to<JsonArray>();

      for (int i = 0; i < profiles->count; i++) {
        JsonObject obj = list.add<JsonObject>();

        profiles->toJson(profiles->items[i], obj);

        obj["id"] = i;
        obj["factory"] = i < profiles->factoryCount;
      }

      sendJson(doc);
    });

    server.on("/api/profiles", HTTP_POST, [this]() {
      if (!authorize() || !canEdit()) return;

      if (!server.hasArg("plain")) {
        error(400, "Missing JSON.");
        return;
      }

      String body = server.arg("plain");

      if (body.length() > 8192) {
        error(413, "Profile is too large.");
        return;
      }

      JsonDocument doc;

      if (deserializeJson(doc, body)) {
        error(400, "Invalid JSON.");
        return;
      }

      Profile profile;

      if (
        !profiles->fromJson(
          doc.as<JsonObjectConst>(),
          profile
        )
      ) {
        error(422, "Invalid profile data.");
        return;
      }

      int id = doc["id"] | -1;

      bool creating = id == -1;

      if (creating) {
        if (profiles->count >= MAX_PROFILES) {
          error(409, "Profile storage is full.");
          return;
        }

        id = profiles->count;
      } else if (
        id < profiles->factoryCount ||
        id >= profiles->count
      ) {
        error(403, "Factory or invalid profile.");
        return;
      }

      Profile previous = profiles->items[id];

      profiles->items[id] = profile;

      if (creating) profiles->count++;

      if (!storage->saveProfiles(*profiles)) {
        profiles->items[id] = previous;

        if (creating) profiles->count--;

        error(500, "Could not save profile.");
        return;
      }

      JsonDocument result;

      result["ok"] = true;
      result["id"] = id;

      sendJson(result);
    });

    server.on(
      "/api/profiles",
      HTTP_DELETE,
      [this]() {
        if (!authorize() || !canEdit()) return;

        if (!server.hasArg("id")) {
          error(400, "Missing profile ID.");
          return;
        }

        int id = server.arg("id").toInt();

        if (
          id < profiles->factoryCount ||
          id >= profiles->count
        ) {
          error(403, "Factory or invalid profile.");
          return;
        }

        Profile removed = profiles->items[id];

        for (
          int i = id;
          i + 1 < profiles->count;
          i++
        ) {
          profiles->items[i] =
            profiles->items[i + 1];
        }

        profiles->count--;

        if (!storage->saveProfiles(*profiles)) {
          for (
            int i = profiles->count;
            i > id;
            i--
          ) {
            profiles->items[i] =
              profiles->items[i - 1];
          }

          profiles->items[id] = removed;
          profiles->count++;

          error(500, "Delete failed.");
          return;
        }

        server.send(
          200,
          "application/json",
          "{\"ok\":true}"
        );
      }
    );

    server.on("/api/logs", HTTP_GET, [this]() {
      if (!authorize()) return;

      JsonDocument doc;

      JsonArray list = doc.to<JsonArray>();

      if (storage->filesystemReady) {
        for (int i = 0; i < MAX_LOGS; i++) {
          if (storage->sequence <= (uint32_t)i) break;

          uint32_t id = storage->sequence - i;

          if (
            LittleFS.exists(
              storage->makeLogPath(id)
            )
          ) {
            list.add(id);
          }
        }
      }

      sendJson(doc);
    });

    server.on("/api/log", HTTP_GET, [this]() {
      if (!authorize()) return;

      if (!server.hasArg("id")) {
        error(400, "Missing session ID.");
        return;
      }

      uint32_t id = server.arg("id").toInt();

      if (
        id == 0 ||
        id > storage->sequence ||
        storage->sequence - id >= MAX_LOGS
      ) {
        error(404, "Invalid session.");
        return;
      }

      String path = storage->makeLogPath(id);

      if (
        storage->logging &&
        path == storage->currentLog
      ) {
        error(409, "Session is still recording.");
        return;
      }

      File file = LittleFS.open(path, "r");

      if (!file) {
        error(404, "Session not found.");
        return;
      }

      server.sendHeader(
        "Content-Disposition",
        "attachment; filename=\"lyrion-" +
        String(id) + ".csv\""
      );

      server.streamFile(file, "text/csv");
      file.close();
    });

    // Over-the-air firmware update. Upload the compiled
    // .bin (Sketch > Export Compiled Binary) as the raw
    // request body of a multipart form.
    server.on(
      "/api/update",
      HTTP_POST,
      [this]() {
        if (!authorize()) return;

        bool ok =
          updateError.length() == 0 &&
          !Update.hasError();

        if (!ok) {
          String message =
            updateError.length()
              ? updateError
              : String(Update.errorString());

          updateError = "";

          error(400, message.c_str());
          return;
        }

        server.send(
          200,
          "application/json",
          "{\"ok\":true}"
        );

        rebootAt = millis() + 1500;
      },
      [this]() {
        HTTPUpload &upload = server.upload();

        if (upload.status == UPLOAD_FILE_START) {
          updateError = "";
          updateActive = false;
          updateCheckedFirstByte = false;

          if (!server.authenticate(
                "admin",
                password.c_str()
              )) {
            updateError = "Not authorized.";
            return;
          }

          if (
            runtime->running() ||
            hardware->stockBusy
          ) {
            updateError =
              "Device is busy. Stop the session first.";
            return;
          }

          if (storage->logging) {
            storage->endLog("UPDATE");
          }

          if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
            updateError =
              String("Update could not start: ") +
              Update.errorString() +
              ". The partition table needs two app slots.";
            return;
          }

          updateActive = true;

        } else if (upload.status == UPLOAD_FILE_WRITE) {
          if (!updateActive) return;

          // ESP32 images always start with 0xE9.
          if (!updateCheckedFirstByte && upload.currentSize > 0) {
            updateCheckedFirstByte = true;
            if (upload.buf[0] != 0xE9) {
              updateError = "Not an ESP32 firmware image.";
              Update.abort();
              updateActive = false;
              return;
            }
          }

          if (
            Update.write(
              upload.buf,
              upload.currentSize
            ) != upload.currentSize
          ) {
            updateError =
              String("Write failed: ") +
              Update.errorString();
            Update.abort();
            updateActive = false;
          }

        } else if (upload.status == UPLOAD_FILE_END) {
          if (!updateActive) return;

          if (!Update.end(true)) {
            updateError =
              String("Update failed: ") +
              Update.errorString();
          }

          updateActive = false;

        } else if (upload.status == UPLOAD_FILE_ABORTED) {
          if (updateActive) Update.abort();

          updateActive = false;
          updateError = "Upload aborted.";
        }
      }
    );

    server.onNotFound([this]() {
      server.send(404, "text/plain", "Not found");
    });
  }
};