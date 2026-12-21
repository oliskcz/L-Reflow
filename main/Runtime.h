#pragma once

#include "Config.h"
#include "Profiles.h"
#include "Hardware.h"
#include "Storage.h"

struct GraphSample {
  uint32_t elapsedMs = 0;

  float actual = 0;
  float target = 0;
};

class Runtime {
public:
  Mode mode = Mode::REFLOW;
  RunState state = RunState::IDLE;

  Profile active;

  bool simulated = false;

  uint32_t elapsedMs = 0;
  uint32_t liquidusMs = 0;

  float current = NAN;
  float target = NAN;

  float minimum = NAN;
  float maximum = NAN;

  float maximumHeatingRate = 0;
  float maximumCoolingRate = 0;

  float rate = 0;

  uint8_t simulationSpeed = 10;
  uint16_t timeScale = 100;

  // Automatic closed-loop setpoint + proportional fan control.
  bool closedLoopEnabled = true;
  int16_t commandedSetpoint = 0;

  GraphSample samples[GRAPH_CAPACITY];

  uint16_t sampleCount = 0;

  int graphWindowS = 300;

  void preview(
    Mode selected,
    const Profile &profile,
    bool simulation = false
  ) {
    if (running()) return;

    active = profile;

    mode = selected;
    simulated = simulation;

    state = RunState::PREVIEW;

    resetMeasurements();
  }

  bool running() const {
    return state == RunState::RUNNING;
  }

  uint32_t durationS() const {
    if (
      mode == Mode::GRAPH ||
      mode == Mode::CHARACTERIZE
    ) {
      return graphWindowS;
    }

    return (uint32_t)(
      (uint64_t)active.duration() *
      timeScale / 100
    );
  }

  float profileTime() const {
    return elapsedMs / 1000.0f *
           100.0f / max(1, (int)timeScale);
  }

  void requestConfirmation() {
    if (state == RunState::PREVIEW) {
      state = RunState::CONFIRM;
    }
  }

  void cancelConfirmation() {
    if (state == RunState::CONFIRM) {
      state = RunState::PREVIEW;
    }
  }

  bool start(
    uint32_t now,
    Hardware &hw,
    Storage &storage
  ) {
    if (state != RunState::CONFIRM) {
      return false;
    }

    if (hw.stockBusy) return false;

    if (!simulated && !hw.temperature.valid) {
      state = RunState::FAULT;
      return false;
    }

    resetMeasurements();

    state = RunState::RUNNING;

    lastUpdate = now;
    lastRecorded = 0;
    lastControl = 0;
    commandedSetpoint = hw.estimatedSetpoint;
    virtualTemperature = 25.0f;

    current = simulated
      ? virtualTemperature
      : hw.temperature.calibrated;

    minimum = current;
    maximum = current;

    target = hasTarget()
      ? active.targetAt(0)
      : NAN;

    pushSample();

    storage.beginLog(
      modeName(mode),
      active.name,
      simulated
    );

    writeSample(hw, storage);

    return true;
  }

  void stop(Storage &storage, RunState reason, Hardware* hw = nullptr) {
    state = reason;

    if (hw && !simulated) {
      if (reason == RunState::FAULT &&
          hw->temperature.valid &&
          hw->temperature.calibrated > 100.0f) {
        hw->setFan(0, 100);
      } else {
        hw->setFan(0, 0);
      }
    }

    storage.endLog(runStateName(reason));
  }

  void reset() {
    if (running()) return;

    state = RunState::IDLE;
    simulated = false;

    resetMeasurements();
  }

  bool hasTarget() const {
    return mode != Mode::GRAPH &&
           mode != Mode::CHARACTERIZE;
  }

  const char* stage() const {
    if (mode == Mode::GRAPH) {
      return "MONITOR";
    }

    if (mode == Mode::CHARACTERIZE) {
      return "MEASURE";
    }

    return active.stageAt((uint32_t)profileTime());
  }

  void update(
    uint32_t now,
    Hardware &hw,
    Storage &storage
  ) {
    if (!running()) return;

    uint32_t dt = now - lastUpdate;

    if (dt < 100) return;

    lastUpdate = now;

    if (
      !simulated &&
      (
        !hw.temperature.valid ||
        now - hw.temperature.timestamp > 2000
      )
    ) {
      stop(storage, RunState::FAULT, &hw);
      return;
    }

    uint32_t virtualDt = dt;

    if (simulated) {
      virtualDt *= simulationSpeed;
    }

    uint32_t durationMs = durationS() * 1000UL;

    bool continuous =
      mode == Mode::GRAPH ||
      mode == Mode::CHARACTERIZE;

    if (!continuous) {
      uint32_t remaining =
        durationMs > elapsedMs
        ? durationMs - elapsedMs
        : 0;

      virtualDt = min(virtualDt, remaining);
    }

    elapsedMs += virtualDt;

    target = hasTarget()
      ? active.targetAt(profileTime())
      : NAN;

    if (simulated) {
      float previous = virtualTemperature;

      float desired = isfinite(target)
        ? target
        : virtualTemperature;

      float dtS = virtualDt / 1000.0f;

      float alpha = 1.0f - expf(-dtS / 8.0f);

      virtualTemperature +=
        (desired - virtualTemperature) * alpha;

      current = virtualTemperature;

      rate = dtS > 0
        ? (virtualTemperature - previous) / dtS
        : 0;
    } else {
      current = hw.temperature.calibrated;
      rate = hw.temperature.rate;
    }

    minimum = min(minimum, current);
    maximum = max(maximum, current);

    maximumHeatingRate =
      max(maximumHeatingRate, rate);

    maximumCoolingRate =
      min(maximumCoolingRate, rate);

    if (
      mode == Mode::REFLOW &&
      current >= active.liquidus
    ) {
      liquidusMs += virtualDt;
    }

    uint32_t interval = 500;

    if (continuous) {
      // Span the selected graph window with the fixed
      // sample buffer (600 s window -> 1000 ms).
      interval = max(
        100UL,
        durationS() * 1000UL / GRAPH_CAPACITY
      );
    } else if (durationS() > 3600) {
      interval = 5000;
    } else if (durationS() > 600) {
      interval = 1000;
    }

    bool finished =
      !continuous &&
      elapsedMs >= durationMs;

    if (
      elapsedMs - lastRecorded >= interval ||
      finished
    ) {
      lastRecorded = elapsedMs;

      pushSample();
      writeSample(hw, storage);
    }

    if (!simulated && hasTarget() && closedLoopEnabled) {
      runClosedLoop(now, hw);
    }

    if (finished) {
      stop(storage, RunState::COMPLETE, &hw);
    }
  }

private:
  uint32_t lastUpdate = 0;
  uint32_t lastRecorded = 0;
  uint32_t lastControl = 0;

  float virtualTemperature = 25;

  // Closed-loop controller for a button-driven hotplate with
  // thermal inertia plus proportional PWM fan cooling.
  void runClosedLoop(uint32_t now, Hardware &hw) {
    if (!isfinite(target) || !isfinite(current)) {
      return;
    }

    float tNow = profileTime();
    float tAhead =
      mode == Mode::REFLOW
        ? tNow + CTRL_LOOKAHEAD_S * 100.0f / max(1, (int)timeScale)
        : tNow;

    float futureTarget = active.targetAt(tAhead);
    if (!isfinite(futureTarget)) {
      futureTarget = target;
    }

    float error = futureTarget - current;

    // --------------------------------------------------------
    // Proportional PWM fan cooling
    // --------------------------------------------------------
    uint8_t profileFan = active.fan1At((uint32_t)tNow);
    uint8_t coolingFan = 0;

    float overshoot = current - target;
    bool coolingStage = futureTarget + 0.5f < target;

    if (overshoot > FAN_ON_ERROR_C) {
      float span = max(1.0f, FAN_FULL_ERROR_C - FAN_ON_ERROR_C);
      float ratio = constrain((overshoot - FAN_ON_ERROR_C) / span, 0.0f, 1.0f);
      coolingFan = (uint8_t)constrain(
        (int)roundf(FAN_MIN_PCT + ratio * (100 - FAN_MIN_PCT)),
        0,
        100
      );
    } else if (coolingStage && overshoot > 0.5f) {
      coolingFan = FAN_MIN_PCT;
    }

    uint8_t desiredFan = max(profileFan, coolingFan);
    if (desiredFan != hw.fanPercent[0]) {
      hw.setFan(0, desiredFan);
    }

    // --------------------------------------------------------
    // Feedforward + PD stock hotplate setpoint control
    // --------------------------------------------------------
    if (!hw.stockKnown || hw.stockBusy) {
      return;
    }

    if (lastControl != 0 && now - lastControl < CTRL_INTERVAL_MS) {
      return;
    }

    // Bias setpoint relative to the lookahead target using error
    // and rate damping so we anticipate ramps and reduce overshoot.
    float safeRate = isfinite(rate) ? rate : 0.0f;
    float desiredSetpoint =
      futureTarget + CTRL_KP * error - CTRL_KD * safeRate;

    // During an active cooldown ramp with plate above target,
    // drop the heater setpoint aggressively toward minimum.
    if (coolingStage && current > target + 2.0f) {
      desiredSetpoint = min(desiredSetpoint, (float)STOCK_MIN);
    }

    int16_t clamped = (int16_t)constrain(
      (int)roundf(desiredSetpoint),
      STOCK_MIN,
      STOCK_MAX
    );

    // Round to 5 C increments to reduce button presses while
    // keeping tracking accurate.
    clamped = (int16_t)((clamped + 2) / 5) * 5;
    clamped = constrain(clamped, (int16_t)STOCK_MIN, (int16_t)STOCK_MAX);

    int delta = clamped - hw.estimatedSetpoint;

    if (abs(delta) < CTRL_MIN_STEP_C) {
      return;
    }

    // Limit burst size per update so button pulses stay short.
    if (delta > CTRL_MAX_STEP_C) {
      clamped = hw.estimatedSetpoint + CTRL_MAX_STEP_C;
    } else if (delta < -CTRL_MAX_STEP_C) {
      clamped = hw.estimatedSetpoint - CTRL_MAX_STEP_C;
    }

    if (hw.startStockMove(clamped)) {
      commandedSetpoint = clamped;
      lastControl = now;
    }
  }

  void resetMeasurements() {
    elapsedMs = 0;
    liquidusMs = 0;

    sampleCount = 0;

    current = NAN;
    target = NAN;

    minimum = NAN;
    maximum = NAN;

    maximumHeatingRate = 0;
    maximumCoolingRate = 0;

    rate = 0;
  }

  void pushSample() {
    if (sampleCount >= GRAPH_CAPACITY) {
      if (
        mode == Mode::GRAPH ||
        mode == Mode::CHARACTERIZE
      ) {
        memmove(
          samples,
          samples + 1,
          sizeof(GraphSample) *
          (GRAPH_CAPACITY - 1)
        );

        sampleCount--;
      } else {
        // Preserve complete long-session graph coverage.
        uint16_t write = 0;

        for (
          uint16_t i = 0;
          i < sampleCount;
          i += 2
        ) {
          samples[write++] = samples[i];
        }

        sampleCount = write;
      }
    }

    samples[sampleCount++] = {
      elapsedMs,
      current,
      target
    };
  }

  void writeSample(
    Hardware &hw,
    Storage &storage
  ) {
    storage.appendLog(
      elapsedMs,
      simulated ? NAN : hw.temperature.raw,
      simulated ? NAN : hw.temperature.filtered,
      current,
      target,
      rate,
      simulated ? 0 : hw.fanPercent[0],
      simulated ? 0 : hw.fanPercent[1],
      stage()
    );
  }
};