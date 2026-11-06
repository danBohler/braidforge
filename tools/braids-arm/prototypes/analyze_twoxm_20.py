#!/usr/bin/env python3
"""Metrics and audition comparisons for the offline 2XM candidates."""
import csv
import os
import wave

import numpy as np


RATE = 96000
ROOT = "/home/bohler/backups/microbraids-2xm-20-20261106"


def read_mono(path):
    with wave.open(path, "rb") as f:
        if f.getnchannels() != 1 or f.getsampwidth() != 2 or f.getframerate() != RATE:
            raise ValueError("unexpected WAV format: " + path)
        data = np.frombuffer(f.readframes(f.getnframes()), dtype="<i2").astype(np.float64)
    return data


def rms(x):
    return float(np.sqrt(np.mean(x * x))) if len(x) else 0.0


def metrics(x):
    peak = float(np.max(np.abs(x)))
    attack = x[: int(0.020 * RATE)]
    body = x[int(0.050 * RATE): int(0.250 * RATE)]
    sustain = x[int(0.500 * RATE): int(1.000 * RATE)]
    spectrum = np.abs(np.fft.rfft(x[int(0.100 * RATE): int(0.600 * RATE)] * np.hanning(int(0.500 * RATE))))
    freqs = np.fft.rfftfreq(int(0.500 * RATE), 1.0 / RATE)
    centroid = float(np.sum(freqs * spectrum) / max(np.sum(spectrum), 1.0))
    # Estimate fundamental from the strongest local peak below 1.5 kHz.
    band = (freqs >= 25) & (freqs <= 1500)
    pitch_hz = float(freqs[band][np.argmax(spectrum[band])]) if np.any(band) else 0.0
    return {
        "rms_attack_0_20ms": rms(attack),
        "rms_body_50_250ms": rms(body),
        "rms_500_1000ms": rms(sustain),
        "peak": peak,
        "clipped_samples": int(np.count_nonzero(np.abs(x) >= 32767)),
        "max_step": float(np.max(np.abs(np.diff(x)))) if len(x) > 1 else 0.0,
        "spectral_centroid_hz": centroid,
        "strongest_low_peak_hz": pitch_hz,
    }


def write_wav(path, samples, channels=1):
    pcm = np.clip(np.rint(samples), -32768, 32767).astype("<i2")
    with wave.open(path, "wb") as f:
        f.setnchannels(channels)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(pcm.tobytes())


rows = []
for name in sorted(os.listdir(ROOT)):
    if not name.endswith(".wav") or name.startswith("compare_"):
        continue
    path = os.path.join(ROOT, name)
    x = read_mono(path)
    row = {"file": name}
    row.update(metrics(x))
    rows.append(row)

with open(os.path.join(ROOT, "metrics.csv"), "w", newline="") as f:
    writer = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
    writer.writeheader()
    writer.writerows(rows)

# Stereo references: original in left, candidate in right. Matched variants
# only attenuate the louder side to the quieter side's 0-20 ms attack RMS.
scenes = [
    (60, 0, 16384, "t00_c50"), (60, 16384, 16384, "t50_c50"),
    (60, 32767, 16384, "t100_c50"), (60, 16384, 0, "t50_c00"),
    (60, 16384, 32767, "t50_c100"), (60, 0, 0, "t00_c00"),
    (60, 32767, 32767, "t100_c100"),
]
for midi, t, c, suffix in scenes:
    for candidate, tag in (("a_balanced", "A"), ("b_aggressive", "B")):
        ref = read_mono(os.path.join(ROOT, "orig_m%02d_%s.wav" % (midi, suffix)))
        cand = read_mono(os.path.join(ROOT, "%s_m%02d_%s.wav" % (candidate, midi, suffix)))
        for matched in (False, True):
            left, right = ref.copy(), cand.copy()
            if matched:
                target = min(rms(left[: int(0.020 * RATE)]), rms(right[: int(0.020 * RATE)]))
                left *= target / max(rms(left[: int(0.020 * RATE)]), 1e-9)
                right *= target / max(rms(right[: int(0.020 * RATE)]), 1e-9)
            label = "matched" if matched else "raw"
            write_wav(os.path.join(ROOT, "compare_m60_%s_%s_%s.wav" % (suffix, tag, label)),
                      np.column_stack((left, right)), channels=2)

print("Rendered/analyzed %d mono WAVs; wrote %d stereo comparisons." % (len(rows), len(scenes) * 2 * 2))
for row in rows:
    if "fast" in row["file"]:
        print("FAST", row["file"], "max_step", row["max_step"], "peak", row["peak"],
              "clips", row["clipped_samples"])
