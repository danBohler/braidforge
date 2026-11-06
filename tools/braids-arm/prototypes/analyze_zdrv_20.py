#!/usr/bin/env python3
"""Offline ZDRV spectra, levels, discontinuities, and audition comparisons."""
import csv
import os
import wave

import numpy as np


RATE = 96000
ROOT = "/home/bohler/backups/microbraids-zdrv-20-20261106"


def read_mono(path):
    with wave.open(path, "rb") as f:
        if f.getnchannels() != 1 or f.getsampwidth() != 2 or f.getframerate() != RATE:
            raise ValueError("unexpected format: " + path)
        return np.frombuffer(f.readframes(f.getnframes()), dtype="<i2").astype(np.float64)


def rms(x):
    return float(np.sqrt(np.mean(x * x))) if len(x) else 0.0


def spectrum(x):
    stable = x[int(0.25 * RATE):int(0.85 * RATE)]
    windowed = stable * np.hanning(len(stable))
    freq = np.fft.rfftfreq(len(stable), 1 / RATE)
    power = np.abs(np.fft.rfft(windowed)) ** 2
    return freq, power


def band_vector(freq, power):
    boundaries = np.geomspace(35.0, 24000.0, 33)
    values = np.array([np.sum(power[(freq >= lo) & (freq < hi)])
                       for lo, hi in zip(boundaries[:-1], boundaries[1:])])
    return values / max(np.sum(values), 1.0)


def distance_db(first, second):
    # Spectral shape comparison, insensitive to overall gain.
    a = 10 * np.log10(np.maximum(first, 1e-7))
    b = 10 * np.log10(np.maximum(second, 1e-7))
    return float(np.sqrt(np.mean((a - b) ** 2)))


def measure(x):
    freq, power = spectrum(x)
    return {
        "rms_first_20ms": rms(x[:int(0.02 * RATE)]),
        "rms_100_500ms": rms(x[int(0.1 * RATE):int(0.5 * RATE)]),
        "rms_500_900ms": rms(x[int(0.5 * RATE):int(0.9 * RATE)]),
        "peak": float(np.max(np.abs(x))),
        "full_scale_samples": int(np.count_nonzero(np.abs(x) >= 32767)),
        "max_adjacent_step": float(np.max(np.abs(np.diff(x)))),
        "centroid_hz": float(np.sum(freq * power) / max(np.sum(power), 1.0)),
        "energy_above_18khz_pct":
            float(100 * np.sum(power[freq >= 18000]) / max(np.sum(power), 1.0)),
    }


def write_stereo(path, left, right):
    data = np.column_stack((left, right))
    pcm = np.clip(np.rint(data), -32768, 32767).astype("<i2")
    with wave.open(path, "wb") as f:
        f.setnchannels(2)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(pcm.tobytes())


rows = []
by_name = {}
for name in sorted(os.listdir(ROOT)):
    if not name.endswith(".wav") or name.startswith("compare_"):
        continue
    x = read_mono(os.path.join(ROOT, name))
    by_name[name] = x
    row = {"file": name}
    row.update(measure(x))
    rows.append(row)
with open(os.path.join(ROOT, "metrics.csv"), "w", newline="") as f:
    writer = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
    writer.writeheader()
    writer.writerows(rows)

spectral_rows = []
for prefix in ("orig", "a_peak", "b_industrial"):
    for midi in (36, 60, 84):
        for timbre in (0, 50, 100):
            controls = (0, 25, 50, 75, 100)
            vectors = [band_vector(*spectrum(by_name[
                "%s_m%02d_t%02d_c%02d.wav" % (prefix, midi, timbre, color)]))
                for color in controls]
            for index in range(4):
                spectral_rows.append({
                    "engine": prefix, "midi": midi, "timbre_pct": timbre,
                    "color_from_pct": controls[index],
                    "color_to_pct": controls[index + 1],
                    "spectral_shape_distance_db": distance_db(vectors[index], vectors[index + 1]),
                })
with open(os.path.join(ROOT, "spectral_steps.csv"), "w", newline="") as f:
    writer = csv.DictWriter(f, fieldnames=list(spectral_rows[0].keys()))
    writer.writeheader()
    writer.writerows(spectral_rows)

for color in (0, 25, 50, 75, 100):
    suffix = "m60_t50_c%02d" % color
    for prefix, short in (("a_peak", "A"), ("b_industrial", "B")):
        original = by_name["orig_" + suffix + ".wav"]
        candidate = by_name[prefix + "_" + suffix + ".wav"]
        for matched in (False, True):
            left = original.copy()
            right = candidate.copy()
            if matched:
                ref_rms = rms(left[int(0.1 * RATE):int(0.5 * RATE)])
                cand_rms = rms(right[int(0.1 * RATE):int(0.5 * RATE)])
                target = min(ref_rms, cand_rms)
                left *= target / max(ref_rms, 1e-9)
                right *= target / max(cand_rms, 1e-9)
            label = "matched" if matched else "raw"
            write_stereo(os.path.join(ROOT, "compare_%s_%s_%s.wav" %
                                      (suffix, short, label)), left, right)

print("%d mono WAVs measured; 20 stereo comparisons; %d adjacent spectral steps" %
      (len(rows), len(spectral_rows)))
for prefix in ("orig", "a_peak", "b_industrial"):
    selected = [r for r in spectral_rows if r["engine"] == prefix and
                r["midi"] == 60 and r["timbre_pct"] == 50]
    print(prefix, "MIDI60/T50 adjacent COLOR spectral distances (dB):",
          [round(r["spectral_shape_distance_db"], 2) for r in selected])
