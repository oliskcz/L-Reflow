#!/usr/bin/env python3
"""Analyze Lyrion Reflow CSV logs and suggest Config.h / profile tuning.

Usage:
    python tools/tune_thermal.py lyrion-3.csv lyrion-4.csv lyrion-6.csv lyrion-8.csv
    python tools/tune_thermal.py ~/Downloads/lyrion-*.csv

Zero external dependencies (Python 3.8+ standard library only).
"""

import argparse
import glob
import math
import os
import re
import statistics
import sys


def natural_sort_key(path):
    parts = re.split(r"(\d+)", os.path.basename(path))
    return [int(p) if p.isdigit() else p.lower() for p in parts]


def load_csv(path):
    meta = {}
    rows = []
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        for raw in f:
            line = raw.strip()
            if not line:
                continue
            if line.startswith("#"):
                kv = line[1:].strip().split("=", 1)
                if len(kv) == 2:
                    meta[kv[0].strip().lower()] = kv[1].strip()
                continue
            if line.startswith("elapsed_ms"):
                continue
            parts = line.split(",")
            if len(parts) < 9:
                continue
            try:
                t = int(parts[0]) / 1000.0
                raw_c = float(parts[1])
                filt_c = float(parts[2])
                meas_c = float(parts[3])
                targ_c = float(parts[4]) if parts[4].lower() != "nan" else math.nan
                rate = float(parts[5]) if parts[5].lower() != "nan" else math.nan
                fan1 = int(parts[6])
                stage = parts[8].strip()
            except ValueError:
                continue
            rows.append({
                "t": t,
                "raw": raw_c,
                "filt": filt_c,
                "meas": meas_c,
                "targ": targ_c,
                "rate": rate,
                "fan1": fan1,
                "stage": stage,
            })
    return meta, rows


def classify_log(meta, rows):
    mode = meta.get("mode", "").upper()
    profile = meta.get("profile", "").lower()
    if mode == "REFLOW":
        return "reflow"
    if "heating" in profile or "heat" in profile:
        return "heating"
    if "passive" in profile:
        return "passive"
    if "fan" in profile or "active" in profile:
        return "active"
    if len(rows) >= 2:
        delta = rows[-1]["meas"] - rows[0]["meas"]
        if delta > 20:
            return "heating"
        if delta < -20:
            avg_fan = sum(r["fan1"] for r in rows) / len(rows)
            return "active" if avg_fan >= 50 else "passive"
    return "unknown"


def peak_slope(rows, window_s=10.0, direction="max"):
    # Use a 5-point median-smoothed series to reject single EMI dips/spikes.
    smoothed = []
    for i in range(len(rows)):
        lo = max(0, i - 2)
        hi = min(len(rows), i + 3)
        smoothed.append((rows[i]["t"], statistics.median(rows[k]["meas"] for k in range(lo, hi))))

    best = (0.0, 0.0, 0.0, 0.0)
    found = False
    j = 0
    for i, (ti, yi) in enumerate(smoothed):
        while j < i and ti - smoothed[j][0] > window_s:
            j += 1
        dt = ti - smoothed[j][0]
        if dt < window_s * 0.85:
            continue
        slope = (yi - smoothed[j][1]) / dt
        if not found:
            best = (slope, smoothed[j][0], smoothed[j][1], yi)
            found = True
        elif direction == "max" and slope > best[0]:
            best = (slope, smoothed[j][0], smoothed[j][1], yi)
        elif direction == "min" and slope < best[0]:
            best = (slope, smoothed[j][0], smoothed[j][1], yi)
    return best if found else None


def fit_newton_cooling(rows, t_min_margin=5.0):
    if len(rows) < 20:
        return None
    sample_rows = rows[:: max(1, len(rows) // 250)]
    best_err = 1e18
    best = None
    min_temp = min(r["meas"] for r in rows)
    max_tamb = int(min(45, max(15, min_temp - 1)))
    for tamb in range(15, max_tamb + 1):
        pts = [
            (r["t"], math.log(r["meas"] - tamb))
            for r in rows
            if r["meas"] > tamb + t_min_margin
        ]
        if len(pts) < 20:
            continue
        n = len(pts)
        sx = sum(p[0] for p in pts)
        sy = sum(p[1] for p in pts)
        sxx = sum(p[0] * p[0] for p in pts)
        sxy = sum(p[0] * p[1] for p in pts)
        denom = n * sxx - sx * sx
        if abs(denom) < 1e-6:
            continue
        slope = (n * sxy - sx * sy) / denom
        if slope >= -1e-6:
            continue
        intercept = (sy - slope * sx) / n
        tau = -1.0 / slope
        t0 = math.exp(intercept) + tamb
        mse = sum(
            (r["meas"] - (tamb + (t0 - tamb) * math.exp(-r["t"] / tau))) ** 2
            for r in sample_rows
        ) / len(sample_rows)
        if mse < best_err:
            best_err = mse
            best = {"tamb": tamb, "t0": t0, "tau": tau, "rmse": math.sqrt(mse)}
    return best


def cool_rate_at(rows, temp, half_band=5.0):
    sub = [r for r in rows if temp - half_band <= r["meas"] <= temp + half_band]
    if len(sub) < 6:
        return None
    dt = sub[-1]["t"] - sub[0]["t"]
    if dt < 3.0:
        return None
    return (sub[-1]["meas"] - sub[0]["meas"]) / dt


def time_between(rows, hi, lo):
    if rows[0]["meas"] < hi:
        return None
    t1 = next((r["t"] for r in rows if r["meas"] <= hi), None)
    t2 = next((r["t"] for r in rows if r["meas"] <= lo), None)
    if t1 is None or t2 is None or t2 <= t1:
        return None
    return t2 - t1


def detect_cool_reheat_spikes(cool_rows):
    """Detect unintended heater re-firing bursts during COOL stage."""
    spikes = []
    i = 0
    n = len(cool_rows)
    while i < n:
        rate = cool_rows[i]["rate"]
        if math.isfinite(rate) and rate > 0.30:
            t0 = cool_rows[i]["t"]
            m_min = min(cool_rows[k]["meas"] for k in range(max(0, i - 5), i + 1))
            m_max = cool_rows[i]["meas"]
            j = i
            while j < n and (
                (math.isfinite(cool_rows[j]["rate"]) and cool_rows[j]["rate"] > 0.05)
                or cool_rows[j]["meas"] >= m_max - 0.5
            ):
                if cool_rows[j]["meas"] > m_max:
                    m_max = cool_rows[j]["meas"]
                j += 1
            if m_max - m_min >= 3.0:
                spikes.append({
                    "t0": t0,
                    "t1": cool_rows[min(j, n - 1)]["t"],
                    "m_min": m_min,
                    "m_max": m_max,
                    "delta": m_max - m_min,
                    "targ": cool_rows[i]["targ"],
                })
            i = max(j, i + 1)
        else:
            i += 1
    return spikes


def analyze_heating(path, meta, rows):
    print(f"\n=== HEATING RATE: {os.path.basename(path)} ===")
    print(f"Firmware: {meta.get('firmware', '?')} | Samples: {len(rows)} | Duration: {rows[-1]['t']:.1f} s")
    print(f"Range: {rows[0]['meas']:.1f} C -> {max(r['meas'] for r in rows):.1f} C")
    s10 = peak_slope(rows, 10.0, "max")
    s5 = peak_slope(rows, 5.0, "max")
    if s10:
        print(f"Peak 10s sustained heating rate: {s10[0]:+.3f} C/s (@ t={s10[1]:.1f}s, {s10[2]:.1f}->{s10[3]:.1f} C)")
    if s5:
        print(f"Peak  5s sustained heating rate: {s5[0]:+.3f} C/s (@ t={s5[1]:.1f}s, {s5[2]:.1f}->{s5[3]:.1f} C)")

    # Estimate steady-state tail noise (last 15% where temp changed < 6 C)
    tail_start = rows[-1]["t"] * 0.85
    tail = [r for r in rows if r["t"] >= tail_start]
    raw_std = None
    rate_std = None
    if len(tail) >= 10 and (max(r["meas"] for r in tail) - min(r["meas"] for r in tail)) < 6.0:
        raw_std = statistics.stdev(r["raw"] for r in tail)
        filt_std = statistics.stdev(r["filt"] for r in tail)
        rates = [r["rate"] for r in tail if math.isfinite(r["rate"])]
        rate_std = statistics.stdev(rates) if len(rates) >= 5 else None
        print(f"Steady-state tail noise: raw_c stdev={raw_std:.2f} C, filtered_c stdev={filt_std:.2f} C"
              + (f", rate_c_s stdev={rate_std:.3f} C/s" if rate_std is not None else ""))

    dups = sum(
        1 for i in range(1, len(rows))
        if rows[i]["raw"] == rows[i - 1]["raw"] and rows[i]["filt"] == rows[i - 1]["filt"]
    )
    if dups > 0:
        print(f"Duplicate rows (logged faster than ADC): {dups}/{len(rows)} ({100 * dups / len(rows):.1f}%)")

    return {"peak_10s": s10[0] if s10 else None, "raw_std": raw_std, "rate_std": rate_std}


def analyze_cooling(kind, path, meta, rows):
    label = "ACTIVE FAN COOLING" if kind == "active" else "PASSIVE COOLING"
    print(f"\n=== {label}: {os.path.basename(path)} ===")
    print(f"Firmware: {meta.get('firmware', '?')} | Samples: {len(rows)} | Duration: {rows[-1]['t']:.1f} s ({rows[-1]['t']/60:.1f} min)")
    print(f"Range: {rows[0]['meas']:.1f} C -> {rows[-1]['meas']:.1f} C | Fan1 values: {sorted(set(r['fan1'] for r in rows))}")
    fit_rows = [r for r in rows if r["fan1"] >= 90] if kind == "active" else rows
    fit = fit_newton_cooling(fit_rows) if len(fit_rows) >= 20 else fit_newton_cooling(rows)
    if fit:
        print(f"Newton fit: Tamb={fit['tamb']} C, T0={fit['t0']:.1f} C, tau={fit['tau']:.1f} s ({fit['tau']/60:.1f} min), RMSE={fit['rmse']:.2f} C")
    s10 = peak_slope(fit_rows if len(fit_rows) >= 20 else rows, 10.0, "min")
    if s10:
        print(f"Peak 10s sustained cool rate: {s10[0]:+.3f} C/s (@ t={s10[1]:.1f}s, {s10[2]:.1f}->{s10[3]:.1f} C)")
    return {"fit": fit, "rows": fit_rows if len(fit_rows) >= 20 else rows, "peak_10s": s10[0] if s10 else None}


def analyze_reflow(path, meta, rows):
    profile_name = meta.get("profile", "?")
    print(f"\n=== REFLOW RUN: {os.path.basename(path)} ({profile_name}) ===")
    print(f"Firmware: {meta.get('firmware', '?')} | End: {meta.get('end', '?')} | Samples: {len(rows)} | Duration: {rows[-1]['t']:.1f} s")

    valid_t = [r for r in rows if math.isfinite(r["targ"])]
    warm_start_c = (valid_t[0]["meas"] - valid_t[0]["targ"]) if valid_t else 0.0
    if warm_start_c >= 8.0:
        print(f"Warm start: plate started {warm_start_c:+.1f} C above initial target ({valid_t[0]['meas']:.1f} vs {valid_t[0]['targ']:.1f} C)")

    max_m = max(rows, key=lambda r: r["meas"])
    max_t = max(valid_t, key=lambda r: r["targ"]) if valid_t else None
    peak_err = (max_m["meas"] - max_t["targ"]) if max_t else 0.0
    peak_lag = (max_m["t"] - max_t["t"]) if max_t else 0.0
    print(f"Peak measured: {max_m['meas']:.2f} C @ t={max_m['t']:.1f} s"
          + (f" | Peak target: {max_t['targ']:.2f} C @ t={max_t['t']:.1f} s (err {peak_err:+.2f} C, lag {peak_lag:+.1f} s)" if max_t else ""))

    stage_stats = {
        "_file": os.path.basename(path),
        "_profile": profile_name,
        "_firmware": meta.get("firmware", "?"),
        "_peak_target": max_t["targ"] if max_t else 0.0,
        "_peak_err": peak_err,
        "_peak_lag": peak_lag,
        "_warm_start_c": warm_start_c,
        "_cool_reheat_spikes": [],
    }
    print("Stage    | Dur(s) | RMSE(C) | AvgErr(M-T) | MaxAbsErr | FanMin | FanMax | FanAvg")
    for st in ("PREHEAT", "SOAK", "REFLOW", "COOL"):
        sub = [r for r in rows if r["stage"] == st and math.isfinite(r["targ"])]
        if not sub:
            continue
        errs = [r["meas"] - r["targ"] for r in sub]
        rmse = math.sqrt(sum(e * e for e in errs) / len(errs))
        avg_e = sum(errs) / len(errs)
        max_e = max(abs(e) for e in errs)
        fans = [r["fan1"] for r in sub]
        avg_f = sum(fans) / len(fans)
        tail_f = sum(fans[-10:]) / max(1, len(fans[-10:]))
        fan_jumps = sum(
            1 for i in range(1, len(fans))
            if 0 < fans[i] < 100 and 0 < fans[i - 1] < 100 and abs(fans[i] - fans[i - 1]) >= 5
        )
        fan_toggles = sum(
            1 for i in range(1, len(fans))
            if (fans[i] == 0) != (fans[i - 1] == 0)
        )
        dur_s = max(1.0, sub[-1]["t"] - sub[0]["t"])
        fan_jumps_per_min = fan_jumps / (dur_s / 60.0)
        settled_rmse = rmse
        if st == "PREHEAT" and warm_start_c >= 8.0:
            settled = [r["meas"] - r["targ"] for r in sub if r["t"] >= 30.0]
            if settled:
                settled_rmse = math.sqrt(sum(e * e for e in settled) / len(settled))

        stage_stats[st] = {
            "rmse": rmse,
            "settled_rmse": settled_rmse,
            "avg_e": avg_e,
            "max_e": max_e,
            "avg_f": avg_f,
            "max_f": max(fans),
            "tail_f": tail_f,
            "end_e": errs[-1],
            "fan_jumps": fan_jumps,
            "fan_jumps_per_min": fan_jumps_per_min,
            "fan_toggles": fan_toggles,
        }
        print(f"{st:8s} | {sub[-1]['t']-sub[0]['t']:6.1f} | {rmse:7.2f} | {avg_e:+11.2f} | {max_e:9.2f} | {min(fans):5d}% | {max(fans):5d}% | {avg_f:5.1f}%")

        if st == "COOL":
            spikes = detect_cool_reheat_spikes(sub)
            stage_stats["_cool_reheat_spikes"] = spikes

    # Diagnostic callouts for this run
    if warm_start_c >= 8.0 and "PREHEAT" in stage_stats:
        print(f"  -> PREHEAT settled RMSE (t>=30s): {stage_stats['PREHEAT']['settled_rmse']:.2f} C (raw {stage_stats['PREHEAT']['rmse']:.2f} C inflated by warm start)")
    if "SOAK" in stage_stats:
        s = stage_stats["SOAK"]
        if s["avg_e"] > 3.0 and s["avg_f"] > 10.0:
            print(f"  -> SOAK overshoot + fan fighting heater: avg {s['avg_e']:+.2f} C, fan {s['avg_f']:.1f}% (check feedforward double-counting / lower CTRL_KP).")
    if peak_lag > 15.0 and peak_err > 1.0:
        print(f"  -> Peak overhang: plate stayed above peak for +{peak_lag:.1f} s (trigger fastCoolDrop immediately at start of COOL).")
    spikes = stage_stats["_cool_reheat_spikes"]
    if spikes:
        desc = ", ".join(f"t={sp['t0']:.0f}-{sp['t1']:.0f}s ({sp['m_min']:.1f}->{sp['m_max']:.1f} C, +{sp['delta']:.1f} C)" for sp in spikes)
        print(f"  -> COOL RE-HEATING BUG detected: {desc}")
        print("     Heater fired mid-COOL! Ensure Runtime.h clamps desiredSetpoint to stockMinSetpoint throughout COOL.")
    # Detect isolated EMI raw ADC spikes (>7 C from neighbors)
    emi_spikes = sum(
        1 for i in range(1, len(rows) - 1)
        if abs(rows[i]["raw"] - 0.5 * (rows[i - 1]["raw"] + rows[i + 1]["raw"])) > 7.0
    )
    if emi_spikes >= 5:
        print(f"  -> EMI ADC spikes: {emi_spikes} single-sample raw_c glitches (>7 C from neighbors); Hardware.h slew-clamp mitigates these.")
    if "COOL" in stage_stats:
        c = stage_stats["COOL"]
        if c["fan_jumps_per_min"] > 18.0:
            print(f"  -> Fan jitter warning: {c['fan_jumps_per_min']:.1f} mid-range jumps/min during COOL (consider FAN_DEADBAND_PCT = 10).")
        if c["end_e"] > 4.0:
            if c["tail_f"] >= 95.0:
                print(f"  -> COOL tail saturated: ended {c['end_e']:+.1f} C above target with fan at {c['tail_f']:.0f}% (extend profile COOL time or move fan closer).")
            else:
                print(f"  -> COOL tail under-driven: ended {c['end_e']:+.1f} C above target with fan only at {c['tail_f']:.0f}% (lower FAN_FULL_ERROR_C to 6.0f).")
    return stage_stats


def print_comparison(passive, active):
    print("\n=== PASSIVE vs ACTIVE COOLING ===")
    print("Temp | Passive (C/s) | Active (C/s) | Speedup")
    for temp in (230, 210, 190, 170, 150, 130, 110, 90, 70, 60, 50):
        rp = cool_rate_at(passive["rows"], temp)
        ra = cool_rate_at(active["rows"], temp)
        if rp is not None and ra is not None and abs(rp) > 1e-4:
            print(f"{temp:3d}C | {rp:+13.3f} | {ra:+12.3f} | {ra/rp:5.2f}x")
    print("\nRange         | Passive         | Active          | Speedup")
    for hi, lo in ((230, 150), (230, 100), (230, 60), (217, 150), (217, 100), (165, 60)):
        tp = time_between(passive["rows"], hi, lo)
        ta = time_between(active["rows"], hi, lo)
        if tp and ta:
            print(f"{hi:3d} -> {lo:3d} C | {tp:5.0f}s ({tp/60:4.1f}m) | {ta:5.0f}s ({ta/60:4.1f}m) | {tp/ta:4.2f}x")


def print_recommendations(heat, passive, active, latest_by_profile):
    reflows = list(latest_by_profile.values())

    if reflows:
        print("\n=== LATEST RUN PER PROFILE (USED FOR TUNING) ===")
        print("File            | Profile             | PeakErr | SoakAvg | CoolRMSE | CoolEnd | TailFan | ReheatSpikes")
        for r in reflows:
            soak_avg = r["SOAK"]["avg_e"] if "SOAK" in r else 0.0
            cool_rmse = r["COOL"]["rmse"] if "COOL" in r else 0.0
            cool_end = r["COOL"]["end_e"] if "COOL" in r else 0.0
            tail_f = r["COOL"]["tail_f"] if "COOL" in r else 0.0
            n_sp = len(r["_cool_reheat_spikes"])
            print(f"{r['_file']:15s} | {r['_profile'][:19]:19s} | {r['_peak_err']:+6.2f}C | {soak_avg:+6.2f}C | {cool_rmse:7.2f}C | {cool_end:+6.1f}C | {tail_f:6.0f}% | {n_sp}")

    print("\n=== RECOMMENDED main/Config.h VALUES ===")

    # Noise / EMA filtering (default to 1.0 C stdev -> 0.16 alpha when no heat log passed)
    raw_std = heat["raw_std"] if heat and heat["raw_std"] is not None else 1.0
    if raw_std >= 1.0:
        filter_alpha = 0.16
        rate_points = 20
        min_rate_samples = 8
    elif raw_std >= 0.6:
        filter_alpha = 0.20
        rate_points = 16
        min_rate_samples = 6
    else:
        filter_alpha = 0.25
        rate_points = 12
        min_rate_samples = 5

    # Pure feedforward lookahead (seconds) from passive thermal time constant
    tau_p = passive["fit"]["tau"] if passive and passive["fit"] else None
    tau_a = active["fit"]["tau"] if active and active["fit"] else None
    if tau_p is None or tau_p > 800:
        lookahead = 15.0
    elif tau_p > 400:
        lookahead = 12.0
    else:
        lookahead = 8.0

    # Baseline PID gains for pure-feedforward + true-error PID (v1.1.1+)
    kp = 2.3
    ki = 0.060
    kd = 3.0
    kp_note = "well-balanced across profiles"

    if reflows:
        peak_errs = [r["_peak_err"] for r in reflows]
        med_peak = statistics.median(peak_errs)
        max_peak = max(peak_errs)
        min_peak = min(peak_errs)
        soak_avgs = [r["SOAK"]["avg_e"] for r in reflows if "SOAK" in r]
        max_soak_over = max(soak_avgs) if soak_avgs else 0.0
        any_soak_fight = any(
            "SOAK" in r and r["SOAK"]["avg_e"] > 3.0 and r["SOAK"]["avg_f"] > 10.0
            for r in reflows
        )
        any_reheat = any(len(r["_cool_reheat_spikes"]) > 0 for r in reflows)

        if any_soak_fight:
            kp = 2.0
            ki = 0.050
            kd = 3.0
            kp_note = f"softened for SOAK overshoot ({max_soak_over:+.1f} C) + ensure error=target-current"
        elif med_peak <= -2.0 and max_peak < 1.5:
            kp = 2.5
            ki = 0.065
            kp_note = f"increase (median peak {med_peak:+.2f} C below target)"
        elif med_peak >= 2.5 or max_peak >= 4.0:
            kp = 1.9
            ki = 0.045
            kd = 3.5
            kp_note = f"reduce (median peak {med_peak:+.2f} C, max {max_peak:+.2f} C overshoot)"
        elif min_peak <= -2.0 and max_peak >= 2.0:
            kp = 2.3
            ki = 0.060
            kd = 3.0
            kp_note = f"balanced (spread {min_peak:+.1f} to {max_peak:+.1f} C across profiles)"

        # Fan curve & deadband aggregated across latest runs
        fan_on = 2.0
        fan_off = 1.0
        fan_full = 6.0
        fan_min = 40
        fan_deadband = 10
        cools = [r["COOL"] for r in reflows if "COOL" in r]
        notes = []
        if any_reheat:
            notes.append(
                "Mid-COOL heater re-firing was detected in one or more logs. "
                "Update Runtime.h so coolingStage forces desiredSetpoint = stockMinSetpoint "
                "whenever current > target - 5 C, and re-test before changing COOL profile times."
            )
        if cools:
            worst_end = max(c["end_e"] for c in cools)
            worst_end_run = max(cools, key=lambda c: c["end_e"])
            max_jpm = max(c["fan_jumps_per_min"] for c in cools)
            if max_jpm <= 8.0:
                fan_deadband = 8
            if worst_end > 4.0 and worst_end_run["tail_f"] >= 95.0:
                notes.append(
                    f"COOL ended {worst_end:+.1f} C above target with fan saturated ({worst_end_run['tail_f']:.0f}%) — "
                    f"extend profile COOL duration or move fan closer to the plate."
                )
            elif worst_end > 4.0 and worst_end_run["tail_f"] < 95.0:
                fan_full = 6.0
                notes.append(
                    f"COOL ended {worst_end:+.1f} C above target while fan was only at {worst_end_run['tail_f']:.0f}% — "
                    f"tightening FAN_FULL_ERROR_C = 6.0f gives full cooling authority earlier."
                )
            elif all(c["rmse"] <= 3.5 and c["end_e"] <= 4.0 for c in cools) and not any_reheat:
                notes.append(
                    f"COOL tracking is spot-on across all latest runs (max end err {worst_end:+.1f} C)."
                )
    else:
        fan_on = 2.0
        fan_off = 1.0
        fan_full = 6.0
        fan_min = 40
        fan_deadband = 10
        notes = []

    print(f"constexpr float CTRL_LOOKAHEAD_S = {lookahead:.1f}f;")
    print(f"constexpr float CTRL_KP = {kp:.1f}f;          // {kp_note}")
    print(f"constexpr float CTRL_KI = {ki:.3f}f;")
    print(f"constexpr float CTRL_KI_MAX_BIAS_C = 30.0f;")
    print(f"constexpr float CTRL_KD = {kd:.1f}f;")
    print(f"constexpr float FILTER_ALPHA = {filter_alpha:.2f}f;")
    print(f"// Hardware.h: RATE_POINTS = {rate_points}, min rateCount = {min_rate_samples}")
    print(f"constexpr float FAN_ON_ERROR_C = {fan_on:.1f}f;")
    print(f"constexpr float FAN_OFF_ERROR_C = {fan_off:.1f}f;")
    print(f"constexpr float FAN_FULL_ERROR_C = {fan_full:.1f}f;")
    print(f"constexpr uint8_t FAN_MIN_PCT = {fan_min};")
    print(f"constexpr uint8_t FAN_DEADBAND_PCT = {fan_deadband};")

    for note in notes:
        print(f"\nNote: {note}")

    if tau_a and active and active["fit"]:
        tamb = active["fit"]["tamb"]
        print("\n=== REALISTIC COOLING DURATIONS (ACTIVE 100% FAN -> 60 C) ===")
        for peak in (165, 235, 249):
            if peak <= 60 or tamb >= 60:
                continue
            est_s = -tau_a * math.log((60.0 - tamb) / (peak - tamb))
            # Add ~15% headroom for PWM modulation & thermal lag
            rec_s = int(math.ceil((est_s * 1.15) / 10.0) * 10)
            # Suggested exponential midpoint at 45% of cooling time
            mid_s = int(round(rec_s * 0.45 / 10.0) * 10)
            mid_t = int(round(tamb + (peak - tamb) * math.exp(-mid_s / (tau_a * 1.15))))
            print(f"  {peak} C -> 60 C: model ~{est_s:.0f} s -> cool segment ~{rec_s} s (mid waypoint +{mid_s}s @ ~{mid_t} C)")

    if heat and heat["peak_10s"]:
        print(f"\nNote: Peak measured heating rate is {heat['peak_10s']:+.2f} C/s; avoid profile ramps faster than this.")
    if tau_p and tau_a:
        print(f"Note: Active fan cooling is {tau_p / tau_a:.2f}x faster than passive (tau {tau_p:.0f}s -> {tau_a:.0f}s).")


def main():
    parser = argparse.ArgumentParser(description="Analyze Lyrion Reflow CSV logs and suggest Config.h tuning.")
    parser.add_argument("files", nargs="+", help="CSV files or glob patterns (heat, passive, active, reflow).")
    args = parser.parse_args()

    paths = []
    for pattern in args.files:
        matches = sorted(glob.glob(os.path.expanduser(pattern)), key=natural_sort_key)
        paths.extend(matches if matches else [pattern])

    if not paths:
        print("No CSV files matched.", file=sys.stderr)
        sys.exit(1)

    heat = passive = active = None
    latest_by_profile = {}
    for path in paths:
        if not os.path.isfile(path):
            print(f"Skipping missing file: {path}", file=sys.stderr)
            continue
        meta, rows = load_csv(path)
        if len(rows) < 5:
            print(f"Skipping too-short file: {path}", file=sys.stderr)
            continue
        kind = classify_log(meta, rows)
        if kind == "heating":
            heat = analyze_heating(path, meta, rows)
        elif kind == "passive":
            passive = analyze_cooling("passive", path, meta, rows)
        elif kind == "active":
            active = analyze_cooling("active", path, meta, rows)
        elif kind == "reflow":
            stats = analyze_reflow(path, meta, rows)
            latest_by_profile[stats["_profile"]] = stats
        else:
            print(f"\nSkipping unrecognized log type: {path} ({meta})")

    if passive and active:
        print_comparison(passive, active)

    if any((heat, passive, active)) or latest_by_profile:
        print_recommendations(heat, passive, active, latest_by_profile)
    else:
        print("No usable logs found.", file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()
