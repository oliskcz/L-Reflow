#pragma once

#include "Config.h"

struct TemperatureReading {
  float raw = NAN;
  float filtered = NAN;
  float calibrated = NAN;

  float rate = 0.0f;

  uint32_t adcMv = 0;
  uint32_t timestamp = 0;

  bool valid = false;
};

class Button {
public:
  uint8_t pin;
  Key key;

  bool raw = false;
  bool stable = false;

  uint32_t changedAt = 0;
  uint32_t pressedAt = 0;
  uint32_t repeatedAt = 0;

  Button(uint8_t p, Key k) : pin(p), key(k) {}

  void begin() {
    pinMode(pin, INPUT_PULLUP);

    raw = digitalRead(pin) == LOW;
    stable = raw;
    changedAt = millis();
  }

  Key update(uint32_t now) {
    bool reading = digitalRead(pin) == LOW;

    if (reading != raw) {
      raw = reading;
      changedAt = now;
    }

    if (now - changedAt < DEBOUNCE_MS) {
      return Key::NONE;
    }

    if (stable != raw) {
      stable = raw;

      if (stable) {
        pressedAt = now;
        repeatedAt = now;
        return key;
      }
    }

    bool repeatable =
      key == Key::UP || key == Key::DOWN;

    if (
      stable &&
      repeatable &&
      now - pressedAt >= REPEAT_DELAY_MS &&
      now - repeatedAt >= REPEAT_MS
    ) {
      repeatedAt = now;
      return key;
    }

    return Key::NONE;
  }
};

class Hardware {
public:
  Button buttons[4] = {
    Button(BTN_UP, Key::UP),
    Button(BTN_DOWN, Key::DOWN),
    Button(BTN_OK, Key::OK),
    Button(BTN_BACK, Key::BACK)
  };

  TemperatureReading temperature;

  float calibrationOffset = 0;

  uint8_t fanPercent[2] = {0, 0};

  int16_t stockMinSetpoint = STOCK_DEFAULT_MIN;
  int16_t estimatedSetpoint = 100;

  bool stockKnown = false;
  bool stockBusy = false;
  bool stockCompleted = false;

  int stockRemaining = 0;
  int stockTotal = 0;

  void begin() {
    for (auto &button : buttons) {
      button.begin();
    }

    const uint8_t stockPins[] = {
      STOCK_SET,
      STOCK_ENT,
      STOCK_UP,
      STOCK_DOWN
    };

    for (uint8_t pin : stockPins) {
      digitalWrite(pin, LOW);
      pinMode(pin, OUTPUT);
    }

    stockRelease();

    setupFan(FAN1_PIN);
    setupFan(FAN2_PIN);

    analogReadResolution(12);
    analogSetPinAttenuation(TC_ADC, ADC_11db);

    analogReadMilliVolts(TC_ADC);

    sampleTemperature(millis());
  }

  Key readButtons(uint32_t now) {
    Key event = Key::NONE;

    for (auto &button : buttons) {
      Key result = button.update(now);

      if (result == Key::BACK) {
        event = result;
      } else if (event == Key::NONE) {
        event = result;
      }
    }

    return event;
  }

  bool sampleTemperature(uint32_t now) {
    uint32_t values[ADC_SAMPLES];

    for (int i = 0; i < ADC_SAMPLES; i++) {
      values[i] = analogReadMilliVolts(TC_ADC);
    }

    for (int i = 1; i < ADC_SAMPLES; i++) {
      uint32_t value = values[i];
      int j = i - 1;

      while (j >= 0 && values[j] > value) {
        values[j + 1] = values[j];
        j--;
      }

      values[j + 1] = value;
    }

    float median =
      (values[ADC_SAMPLES / 2] +
       values[ADC_SAMPLES / 2 - 1]) * 0.5f;

    float pinMv = median * ADC_SCALE;

    float amplifierMv =
      pinMv *
      (DIVIDER_TOP + DIVIDER_BOTTOM) /
      DIVIDER_BOTTOM;

    float raw =
      (amplifierMv - TEMP_OFFSET_MV) /
      TEMP_MV_PER_C;

    bool valid =
      isfinite(raw) &&
      median > 30 &&
      median < 3050 &&
      raw >= SENSOR_MIN_C &&
      raw <= SENSOR_MAX_C;

    if (!valid) {
      invalidStreak++;

      // Ignore brief EMI spikes (e.g. mains relay switching)
      // until SENSOR_FAULT_COUNT consecutive reads fail.
      // Preserve last good raw/adcMv while ignoring the spike.
      if (invalidStreak < SENSOR_FAULT_COUNT &&
          temperature.valid &&
          isfinite(temperature.filtered)) {
        return true;
      }

      temperature.adcMv = (uint32_t)median;
      temperature.raw = raw;
      temperature.timestamp = now;
      temperature.valid = false;
      temperature.filtered = NAN;
      temperature.calibrated = NAN;
      temperature.rate = 0;

      rateCount = 0;
      return false;
    }

    temperature.adcMv = (uint32_t)median;
    temperature.raw = raw;
    invalidStreak = 0;
    temperature.timestamp = now;

    if (!isfinite(temperature.filtered)) {
      temperature.filtered = raw;
    } else {
      // Slew-clamp single-tick raw delta to +/-6 C (24 C/s at 250 ms)
      // so isolated EMI/mains-switching ADC glitches cannot yank the
      // filtered reading or trigger false fan cutoffs.
      float delta = constrain(raw - temperature.filtered, -6.0f, 6.0f);
      temperature.filtered += FILTER_ALPHA * delta;
    }

    temperature.calibrated =
      temperature.filtered + calibrationOffset;

    temperature.valid =
      isfinite(temperature.calibrated) &&
      temperature.calibrated >= SENSOR_MIN_C &&
      temperature.calibrated <= SENSOR_MAX_C;

    if (temperature.valid) {
      updateRate(now, temperature.calibrated);
    }

    return temperature.valid;
  }

  void setCalibration(float offset) {
    calibrationOffset = offset;
    rateCount = 0;

    if (isfinite(temperature.filtered)) {
      temperature.calibrated =
        temperature.filtered + offset;
    }
  }

  bool setFan(uint8_t index, uint8_t percent) {
    if (index > 1) return false;

    int pin = index == 0 ? FAN1_PIN : FAN2_PIN;

    if (pin < 0) return false;

    percent = min((int)percent, 100);
    uint8_t previous = fanPercent[index];

    if (!FAN_PWM_VALIDATED || !fanPwmReady[index]) {
      fanKickUntil[index] = 0;
      if (!FAN_PWM_VALIDATED && percent != 0 && percent != 100) {
        return false;
      }

      digitalWrite(pin, percent ? HIGH : LOW);
    } else if (percent == 0) {
      fanKickUntil[index] = 0;
      ledcWrite(pin, 0);
    } else if (previous == 0 && percent < 100) {
      // Brief 100% kick-start pulse so DC fans don't stall at low PWM.
      fanKickUntil[index] = millis() + FAN_KICKSTART_MS;
      ledcWrite(pin, FAN_PWM_MAX);
    } else if (fanKickUntil[index] == 0) {
      ledcWrite(pin, fanDuty(percent));
    }

    fanPercent[index] = percent;
    return true;
  }

  void updateFan(uint32_t now) {
    if (!FAN_PWM_VALIDATED) return;

    for (uint8_t i = 0; i < 2; i++) {
      if (fanKickUntil[i] == 0) continue;

      if ((int32_t)(now - fanKickUntil[i]) >= 0) {
        fanKickUntil[i] = 0;
        int pin = i == 0 ? FAN1_PIN : FAN2_PIN;
        if (pin >= 0 && fanPwmReady[i]) {
          ledcWrite(pin, fanDuty(fanPercent[i]));
        }
      }
    }
  }

  void setStockMin(int16_t minC) {
    stockMinSetpoint = constrain(minC, (int16_t)STOCK_MIN, (int16_t)STOCK_MAX_MIN_LIMIT);
    if (estimatedSetpoint < stockMinSetpoint) {
      estimatedSetpoint = stockMinSetpoint;
    }
  }

  bool isStockPulseIdle() const {
    return !stockBusy || pulseState == 2;
  }

  void synchronizeStock(int16_t setpoint) {
    if (stockBusy) return;

    estimatedSetpoint =
      constrain(setpoint, stockMinSetpoint, (int16_t)STOCK_MAX);

    stockKnown = true;
  }

  bool startStockMove(int16_t target) {
    if (stockBusy || !stockKnown) return false;

    if (
      target < stockMinSetpoint ||
      target > STOCK_MAX
    ) {
      return false;
    }

    int delta = target - estimatedSetpoint;

    if (delta == 0) return false;

    stockTarget = target;
    stockStepPin = delta > 0 ? STOCK_UP : STOCK_DOWN;

    stockTotal = abs(delta);
    stockRemaining = stockTotal;

    stockStage = 0;
    stockKnown = false;
    stockBusy = true;
    stockCompleted = false;
    finishingEarly = false;
    queuedStockTarget = -1;

    stockRelease();
    pulse(STOCK_SET, millis());

    return true;
  }

  // Cleanly close an in-flight stock button burst by sending ENT
  // without losing setpoint sync, optionally chaining a follow-up
  // move (e.g. immediate shutdown to stockMinSetpoint).
  void finishStockEarly(int16_t followUpTarget = -1) {
    if (!stockBusy) {
      if (followUpTarget >= stockMinSetpoint &&
          followUpTarget <= STOCK_MAX &&
          stockKnown &&
          estimatedSetpoint != followUpTarget) {
        startStockMove(followUpTarget);
      }
      return;
    }

    queuedStockTarget = followUpTarget;

    if (stockStage == 0 || stockStage == 1) {
      stockRemaining = 0;
      finishingEarly = true;
      // Only snapshot stockTarget now if no step pulse is currently
      // HIGH; otherwise updateStock() snapshots it after the in-flight
      // pulse finishes updating estimatedSetpoint (prevents 1 C drift).
      if (!(stockStage == 1 && pulseState == 1)) {
        stockTarget = estimatedSetpoint;
      }
    }
  }

  void stockRelease() {
    digitalWrite(STOCK_SET, LOW);
    digitalWrite(STOCK_ENT, LOW);
    digitalWrite(STOCK_UP, LOW);
    digitalWrite(STOCK_DOWN, LOW);
  }

  void cancelStock() {
    stockRelease();

    stockBusy = false;
    stockKnown = false;
    stockCompleted = false;
    finishingEarly = false;
    queuedStockTarget = -1;
    pulseState = 0;
  }

  void updateStock(uint32_t now) {
    if (!stockBusy) return;

    if (pulseState == 1) {
      if (now - pulseStarted >= STOCK_PRESS_MS) {
        digitalWrite(activePin, LOW);

        if (stockStage == 1) {
          estimatedSetpoint = constrain(
            (int16_t)(estimatedSetpoint + (stockStepPin == STOCK_UP ? 1 : -1)),
            stockMinSetpoint,
            (int16_t)STOCK_MAX
          );
        }

        pulseStarted = now;
        pulseState = 2;
      }

      return;
    }

    if (pulseState != 2) return;

    if (now - pulseStarted < STOCK_GAP_MS) {
      return;
    }

    if (stockStage == 0) {
      if (stockRemaining > 0) {
        stockStage = 1;
        pulse(stockStepPin, now);
      } else {
        if (finishingEarly) {
          stockTarget = estimatedSetpoint;
        }
        stockStage = 2;
        pulse(STOCK_ENT, now);
      }
      return;
    }

    if (stockStage == 1) {
      if (stockRemaining > 0) {
        stockRemaining--;
      }

      if (stockRemaining > 0) {
        pulse(stockStepPin, now);
      } else {
        if (finishingEarly) {
          stockTarget = estimatedSetpoint;
        }
        stockStage = 2;
        pulse(STOCK_ENT, now);
      }

      return;
    }

    stockRelease();

    estimatedSetpoint = stockTarget;
    stockBusy = false;
    stockCompleted = true;
    finishingEarly = false;

    // The command completed, so the estimate now matches
    // the requested setpoint. Keep it trusted so the next
    // adjustment does not force a verification first.
    // Synchronization is only required again after a
    // cancelled move or on a fresh boot.
    stockKnown = true;

    pulseState = 0;

    if (queuedStockTarget >= stockMinSetpoint &&
        queuedStockTarget <= STOCK_MAX) {
      int16_t nextTarget = queuedStockTarget;
      queuedStockTarget = -1;

      if (nextTarget != estimatedSetpoint) {
        startStockMove(nextTarget);
      }
    }
  }

private:
  static constexpr int RATE_POINTS = 20;

  float rateTemps[RATE_POINTS] = {};
  uint32_t rateTimes[RATE_POINTS] = {};
  int rateCount = 0;

  uint32_t fanKickUntil[2] = {0, 0};
  bool fanPwmReady[2] = {false, false};

  uint8_t invalidStreak = 0;
  uint8_t pulseState = 0;
  uint8_t activePin = 0;
  uint8_t stockStepPin = 0;
  uint8_t stockStage = 0;

  int16_t stockTarget = 0;
  int16_t queuedStockTarget = -1;
  bool finishingEarly = false;
  uint32_t pulseStarted = 0;

  static uint32_t fanDuty(uint8_t percent) {
    return (percent * FAN_PWM_MAX) / 100UL;
  }

  void setupFan(int pin) {
    if (pin < 0) return;

    uint8_t index = (pin == FAN1_PIN) ? 0 : 1;
    fanPwmReady[index] = false;

    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);

    if (FAN_PWM_VALIDATED) {
      // ESP32-S3 LEDC defaults to XTAL_CLK (40 MHz). With 8-bit
      // resolution the minimum frequency is 152.6 Hz, so 100 Hz
      // fails ledcAttach(). 10-bit resolution lowers f_min to 38.1 Hz.
      if (!ledcAttach(pin, FAN_PWM_FREQ_HZ, FAN_PWM_BITS)) {
        Serial.printf("Fan PWM attach failed on pin %d (%lu Hz, %u-bit); falling back to ON/OFF\n",
                      pin, (unsigned long)FAN_PWM_FREQ_HZ, FAN_PWM_BITS);
        digitalWrite(pin, LOW);
      } else {
        fanPwmReady[index] = true;
        ledcWrite(pin, 0);
      }
    }
  }

  void pulse(uint8_t pin, uint32_t now) {
    activePin = pin;
    pulseStarted = now;
    pulseState = 1;

    digitalWrite(pin, HIGH);
  }

  void updateRate(uint32_t now, float value) {
    if (rateCount == RATE_POINTS) {
      memmove(
        rateTemps,
        rateTemps + 1,
        sizeof(float) * (RATE_POINTS - 1)
      );

      memmove(
        rateTimes,
        rateTimes + 1,
        sizeof(uint32_t) * (RATE_POINTS - 1)
      );

      rateCount--;
    }

    rateTemps[rateCount] = value;
    rateTimes[rateCount] = now;
    rateCount++;

    if (rateCount < 8) {
      temperature.rate = NAN;
      return;
    }

    float sx = 0;
    float sy = 0;
    float sxx = 0;
    float sxy = 0;

    for (int i = 0; i < rateCount; i++) {
      float x =
        (rateTimes[i] - rateTimes[0]) / 1000.0f;

      float y = rateTemps[i];

      sx += x;
      sy += y;
      sxx += x * x;
      sxy += x * y;
    }

    float denominator =
      rateCount * sxx - sx * sx;

    if (fabsf(denominator) > 0.001f) {
      temperature.rate =
        (rateCount * sxy - sx * sy) /
        denominator;
    }
  }
};