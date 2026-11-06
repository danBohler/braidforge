#!/usr/bin/env python3
"""Measure offline INHR/FMBS control variants and make level-matched A/B WAVs."""
import csv
import math
import sys
import wave
from pathlib import Path

import numpy as np

RATE = 96000


def read(path):
    with wave.open(str(path), "rb") as f:
        assert (f.getnchannels(), f.getsampwidth(), f.getframerate()) == (1, 2, RATE)
        return np.frombuffer(f.readframes(f.getnframes()), dtype="<i2").astype(np.float64)


def rms(data):
    return float(np.sqrt(np.mean(data * data)))


def metric(data):
    attack = data[:RATE // 10]
    body = data[RATE // 10:RATE // 2]
    tail = data[3 * RATE // 2:2 * RATE]
    return dict(attack_rms=rms(attack), body_rms=rms(body), tail_rms=rms(tail),
                peak=float(np.max(np.abs(data))),
                clipped=int(np.count_nonzero(np.abs(data) >= 32767)),
                max_step=int(np.max(np.abs(np.diff(data)))))


def spectrum(data):
    # First 100 ms, where the low-COLOR transient is still present.
    part = data[:RATE // 10]
    window = np.hanning(len(part))
    values = np.abs(np.fft.rfft(part * window)) ** 2
    freq = np.fft.rfftfreq(len(part), 1 / RATE)
    edges = np.geomspace(35, 22000, 33)
    bands = np.array([np.sum(values[(freq >= lo) & (freq < hi)])
                      for lo, hi in zip(edges[:-1], edges[1:])])
    return bands / max(np.sum(bands), 1)


def spectral_distance(a, b):
    a_db = 10 * np.log10(np.maximum(a, 1e-7))
    b_db = 10 * np.log10(np.maximum(b, 1e-7))
    return float(np.sqrt(np.mean((a_db - b_db) ** 2)))


def write_pair(path, original, variant, matched):
    left, right = original.copy(), variant.copy()
    if matched:
        a = rms(left[:RATE // 10])
        b = rms(right[:RATE // 10])
        target = min(a, b)
        left *= target / max(a, 1e-9)
        right *= target / max(b, 1e-9)
    stereo = np.column_stack([left, right])
    with wave.open(str(path), "wb") as f:
        f.setnchannels(2)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(np.clip(np.rint(stereo), -32768, 32767).astype("<i2").tobytes())


def span_db(values):
    positive = [v for v in values if v > 0]
    return 20 * math.log10(max(positive) / min(positive)) if positive else 0


def main(root):
    files = sorted(root.glob("*.wav"))
    files = [file for file in files if not file.name.startswith("compare_")]
    if len(files) != 76:
        raise ValueError("Expected 76 mono source WAVs, found %d" % len(files))
    data = {file.name: read(file) for file in files}
    rows = [dict(file=name, **metric(samples)) for name, samples in data.items()]
    with (root / "metrics.csv").open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    summary = []
    for engine in ("inhr", "fmbs"):
        for midi in (36, 60, 84):
            for family in ("original", "variant"):
                prefix = "%s_%s_m%02d" % (engine, family, midi)
                t = [data["%s_t%03d_c050.wav" % (prefix, value)] for value in (0, 50, 100)]
                c = [data["%s_t050_c%03d.wav" % (prefix, value)] for value in (0, 50, 100)]
                timbre_quarters = [data["%s_t%03d_c050.wav" % (prefix, value)]
                                   for value in (0, 25, 50, 75, 100)] if midi == 60 else t
                color_quarters = [data["%s_t050_c%03d.wav" % (prefix, value)]
                                  for value in (0, 25, 50, 75, 100)] if midi == 60 else c
                t_steps = [spectral_distance(spectrum(a), spectrum(b))
                           for a, b in zip(timbre_quarters, timbre_quarters[1:])]
                c_steps = [spectral_distance(spectrum(a), spectrum(b))
                           for a, b in zip(color_quarters, color_quarters[1:])]
                summary.append(dict(engine=engine, midi=midi, family=family,
                    timbre_spectral_0_50=spectral_distance(spectrum(t[0]), spectrum(t[1])),
                    timbre_spectral_50_100=spectral_distance(spectrum(t[1]), spectrum(t[2])),
                    color_spectral_0_50=spectral_distance(spectrum(c[0]), spectrum(c[1])),
                    color_spectral_50_100=spectral_distance(spectrum(c[1]), spectrum(c[2])),
                    timbre_min_step_db=min(t_steps), color_min_step_db=min(c_steps),
                    color_attack_span_db=span_db([metric(x)["attack_rms"] for x in c]),
                    color_body_span_db=span_db([metric(x)["body_rms"] for x in c]),
                    max_peak=max(metric(x)["peak"] for x in t + c),
                    clipped=sum(metric(x)["clipped"] for x in t + c)))
    with (root / "summary.csv").open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=list(summary[0]))
        writer.writeheader()
        writer.writerows(summary)
    for engine in ("inhr", "fmbs"):
        for t, c in ((0, 50), (25, 50), (50, 0), (50, 25), (50, 50),
                     (50, 75), (50, 100), (75, 50), (100, 50)):
            suffix = "m60_t%03d_c%03d.wav" % (t, c)
            original = data["%s_original_%s" % (engine, suffix)]
            variant = data["%s_variant_%s" % (engine, suffix)]
            for matched in (False, True):
                label = "matched" if matched else "raw"
                write_pair(root / ("compare_%s_m60_t%03d_c%03d_%s.wav" %
                                   (engine, t, c, label)), original, variant, matched)
    print("76 mono WAVs, 36 stereo A/B WAVs; original left, variant right")
    for row in summary:
        print(row["engine"], row["midi"], row["family"],
              "color attack span %.2f dB" % row["color_attack_span_db"],
              "color spectrum %.2f/%.2f dB" %
              (row["color_spectral_0_50"], row["color_spectral_50_100"]),
              "timbre spectrum %.2f/%.2f dB" %
              (row["timbre_spectral_0_50"], row["timbre_spectral_50_100"]),
              "min adjacent steps T/C %.2f/%.2f dB" %
              (row["timbre_min_step_db"], row["color_min_step_db"]),
              "clipped", row["clipped"])


if __name__ == "__main__":
    main(Path(sys.argv[1]))
