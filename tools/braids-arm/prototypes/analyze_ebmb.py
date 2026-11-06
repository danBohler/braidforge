#!/usr/bin/env python3
"""Offline metrics and level-matched listening pairs for EBMB prototypes."""
import csv
import math
import struct
import sys
import wave
from pathlib import Path

RATE = 96000
ENGINES = ("fmbs", "solid", "cmi", "industrial")
MODES = ("solid", "cmi", "industrial")


def read_wav(path):
    with wave.open(str(path), "rb") as w:
        assert w.getframerate() == RATE and w.getsampwidth() == 2
        assert w.getnchannels() == 1
        return struct.unpack("<{}h".format(w.getnframes()), w.readframes(w.getnframes()))


def rms(data, start, end):
    a = int(start * RATE / 1000)
    b = min(len(data), int(end * RATE / 1000))
    part = data[a:b]
    return math.sqrt(sum(x * x for x in part) / max(1, len(part)))


def fft_magnitudes(data, start_ms, size):
    start = int(start_ms * RATE / 1000)
    block = [0j] * size
    available = min(size, len(data) - start)
    if available <= 0:
        return [0.0] * (size // 2 + 1)
    for i in range(available):
        window = 0.5 - 0.5 * math.cos(2 * math.pi * i / max(1, available - 1))
        block[i] = complex(data[start + i] * window, 0)
    j = 0
    for i in range(1, size):
        bit = size >> 1
        while j & bit:
            j ^= bit
            bit >>= 1
        j ^= bit
        if i < j:
            block[i], block[j] = block[j], block[i]
    length = 2
    while length <= size:
        angle = -2 * math.pi / length
        root = complex(math.cos(angle), math.sin(angle))
        for base in range(0, size, length):
            factor = 1 + 0j
            half = length >> 1
            for i in range(base, base + half):
                a = block[i]
                b = factor * block[i + half]
                block[i] = a + b
                block[i + half] = a - b
                factor *= root
        length <<= 1
    return [abs(x) for x in block[:size // 2 + 1]]


def centroid(spectrum, size):
    top = min(len(spectrum) - 1, int(20000 * size / RATE))
    denom = sum(spectrum[1:top + 1])
    if denom < 1:
        return 0.0
    return sum((i * RATE / size) * spectrum[i]
               for i in range(1, top + 1)) / denom


def spectral_distance(a, b):
    sa, sb = sum(a), sum(b)
    if min(sa, sb) < 1:
        return ""
    return sum(abs(x / sa - y / sb) for x, y in zip(a, b)) / 2


def pitch_estimate(data, expected_midi):
    size = 32768
    mag = fft_magnitudes(data, 250, size)
    expected = 440.0 * 2 ** ((expected_midi - 69) / 12.0)
    lo = max(1, int(expected * 0.8 * size / RATE))
    hi = min(len(mag) - 2, int(expected * 1.2 * size / RATE))
    peak = max(range(lo, hi + 1), key=lambda i: mag[i])
    left, middle, right = [math.log(max(1.0, mag[i]))
                           for i in (peak - 1, peak, peak + 1)]
    denom = left - 2 * middle + right
    offset = 0 if denom == 0 else 0.5 * (left - right) / denom
    hz = (peak + max(-0.5, min(0.5, offset))) * RATE / size
    return hz, 1200 * math.log2(hz / expected)


def write_stereo(path, left, right, left_gain=1.0, right_gain=1.0):
    with wave.open(str(path), "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(RATE)
        out = bytearray()
        for x, y in zip(left, right):
            x = max(-32768, min(32767, round(x * left_gain)))
            y = max(-32768, min(32767, round(y * right_gain)))
            out.extend(struct.pack("<hh", x, y))
        w.writeframes(out)


def main(folder):
    folder = Path(folder)
    mono_paths = sorted(folder.glob("*.wav"))
    audio = {p.stem: read_wav(p) for p in mono_paths
             if not p.stem.startswith("compare_")}
    assert len(audio) == 64, "expected 16 scenarios x 4 engines, got {}".format(len(audio))
    spectra = {stem: fft_magnitudes(data, 30, 4096) for stem, data in audio.items()}
    rows = []
    for stem, data in sorted(audio.items()):
        engine, scenario = stem.split("_", 1)
        spec = spectra[stem]
        row = {
            "engine": engine,
            "scenario": scenario,
            "attack_rms_0_20ms": round(rms(data, 0, 20), 2),
            "body_rms_50_250ms": round(rms(data, 50, 250), 2),
            "sustain_rms_500_1000ms": round(rms(data, 500, 1000), 2),
            "peak": max(abs(x) for x in data),
            "clipped_samples": sum(abs(x) >= 32767 for x in data),
            "spectral_centroid_30ms_hz": round(centroid(spec, 4096), 1),
        }
        reference = spectra.get("fmbs_" + scenario)
        if engine != "fmbs" and reference:
            row["spectral_distance_from_fmbs"] = round(
                spectral_distance(spec, reference), 4)
        axis_reference = None
        if scenario in ("m48_tmid", "m48_thi"):
            axis_reference = spectra[engine + "_m48_tlo"]
        elif scenario in ("m48_cmid", "m48_chi"):
            axis_reference = spectra[engine + "_m48_clo"]
        if axis_reference:
            row["spectral_distance_from_axis_low"] = round(
                spectral_distance(spec, axis_reference), 4)
        if scenario in ("m36_mid", "m48_mid", "m60_mid"):
            midi = int(scenario.split("_")[0][1:])
            hz, cents = pitch_estimate(data, midi)
            row["pitch_estimate_hz"] = round(hz, 2)
            row["pitch_error_cents"] = round(cents, 2)
        rows.append(row)
    fields = ["engine", "scenario", "attack_rms_0_20ms",
              "body_rms_50_250ms", "sustain_rms_500_1000ms", "peak",
              "clipped_samples", "spectral_centroid_30ms_hz",
              "spectral_distance_from_fmbs", "spectral_distance_from_axis_low",
              "pitch_estimate_hz",
              "pitch_error_cents"]
    with (folder / "metrics.csv").open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)

    comparisons = ("m48_lo", "m48_mid", "m48_hi", "ebm_136bpm")
    for scenario in comparisons:
        reference = audio["fmbs_" + scenario]
        ref_rms = rms(reference, 0, 80)
        for engine in MODES:
            variant = audio[engine + "_" + scenario]
            variant_rms = rms(variant, 0, 80)
            raw = "compare_{}_{}_raw.wav".format(engine, scenario)
            write_stereo(folder / raw, reference, variant)
            target = min(ref_rms, variant_rms)
            level = "compare_{}_{}_level.wav".format(engine, scenario)
            write_stereo(folder / level, reference, variant,
                         target / ref_rms, target / variant_rms)
    print("analyzed {} mono renders and wrote 24 stereo comparisons".format(len(rows)))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: analyze_ebmb.py OUTPUT_DIRECTORY")
    main(sys.argv[1])
