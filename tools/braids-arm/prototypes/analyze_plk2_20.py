#!/usr/bin/env python3
"""Offline PLK2 2.0 WAV measurements and paired listening files."""

import csv
import math
import struct
import sys
import wave
from pathlib import Path

RATE = 96000
NFFT = 4096


def read_mono(path):
    with wave.open(str(path), "rb") as sound:
        assert sound.getnchannels() == 1
        assert sound.getsampwidth() == 2
        assert sound.getframerate() == RATE
        data = sound.readframes(sound.getnframes())
    return struct.unpack("<{}h".format(len(data) // 2), data)


def rms(samples, start_ms, end_ms):
    section = samples[int(start_ms * RATE / 1000):int(end_ms * RATE / 1000)]
    return math.sqrt(sum(value * value for value in section) / len(section))


def magnitude_spectrum(samples, start_ms, size=NFFT):
    start = int(start_ms * RATE / 1000)
    data = [complex(samples[start + i] *
                    (0.5 - 0.5 * math.cos(2 * math.pi * i / (size - 1))))
            for i in range(size)]
    j = 0
    for i in range(1, size):
        bit = size >> 1
        while j & bit:
            j ^= bit
            bit >>= 1
        j ^= bit
        if i < j:
            data[i], data[j] = data[j], data[i]
    length = 2
    while length <= size:
        phase = -2 * math.pi / length
        wr = complex(math.cos(phase), math.sin(phase))
        for base in range(0, size, length):
            w = 1 + 0j
            for i in range(base, base + length // 2):
                u = data[i]
                v = w * data[i + length // 2]
                data[i] = u + v
                data[i + length // 2] = u - v
                w *= wr
        length <<= 1
    return [abs(value) for value in data[:size // 2 + 1]]


def centroid(spectrum):
    limit = int(20000 * NFFT / RATE)
    total = sum(spectrum[1:limit + 1])
    if total < 1:
        return 0.0
    return sum(i * RATE / NFFT * spectrum[i]
               for i in range(1, limit + 1)) / total


def distance(a, b):
    sa, sb = sum(a), sum(b)
    if min(sa, sb) < 1:
        return None
    return sum(abs(x / sa - y / sb) for x, y in zip(a, b)) / 2


def estimated_pitch(samples, midi):
    size = 32768
    spectrum = magnitude_spectrum(samples, 250, size)
    expected = 440 * 2 ** ((midi - 69) / 12)
    first = max(1, int(expected * 0.85 * size / RATE))
    last = min(len(spectrum) - 2, int(expected * 1.15 * size / RATE) + 1)
    peak = max(range(first, last + 1), key=lambda index: spectrum[index])
    left = math.log(max(1, spectrum[peak - 1]))
    middle = math.log(max(1, spectrum[peak]))
    right = math.log(max(1, spectrum[peak + 1]))
    denominator = left - 2 * middle + right
    delta = 0 if denominator == 0 else 0.5 * (left - right) / denominator
    return (peak + max(-0.5, min(0.5, delta))) * RATE / size


def write_pair(path, left, right, left_gain=1.0, right_gain=1.0):
    assert len(left) == len(right)
    with wave.open(str(path), "wb") as sound:
        sound.setnchannels(2)
        sound.setsampwidth(2)
        sound.setframerate(RATE)
        frames = bytearray()
        for a, b in zip(left, right):
            aa = max(-32768, min(32767, round(a * left_gain)))
            bb = max(-32768, min(32767, round(b * right_gain)))
            frames.extend(struct.pack("<hh", aa, bb))
        sound.writeframes(frames)


def main(folder):
    folder = Path(folder)
    filenames = sorted(folder.glob("*.wav"))
    raw = {name.stem: read_mono(name) for name in filenames
           if not name.stem.startswith("compare_")}
    assert len(raw) == 51, len(raw)
    spectra = {stem: (magnitude_spectrum(audio, 5),
                      magnitude_spectrum(audio, 120))
               for stem, audio in raw.items()}
    rows = []
    for stem, audio in sorted(raw.items()):
        engine, scenario = stem.split("_", 1)
        attack, body = spectra[stem]
        peak = max(abs(value) for value in audio)
        clipped = sum(value <= -32767 or value >= 32767 for value in audio)
        row = {
            "engine": engine,
            "scenario": scenario,
            "attack_rms_0_50ms": round(rms(audio, 0, 50), 2),
            "body_rms_100_300ms": round(rms(audio, 100, 300), 2),
            "tail_rms_500_1000ms": round(rms(audio, 500, 1000), 2),
            "peak": peak,
            "clipped_samples": clipped,
            "max_sample_step": max(abs(b - a) for a, b in zip(audio, audio[1:])),
            "attack_centroid_hz": round(centroid(attack), 1),
            "body_centroid_hz": round(centroid(body), 1),
        }
        if engine != "original":
            reference = spectra.get("original_" + scenario)
            if reference:
                row["attack_distance_to_original"] = round(
                    distance(attack, reference[0]), 3)
                d = distance(body, reference[1])
                row["body_distance_to_original"] = "" if d is None else round(d, 3)
        if scenario in ("m36_mid", "m60_mid", "m84_mid"):
            midi = int(scenario[1:3])
            hz = estimated_pitch(audio, midi)
            expected = 440 * 2 ** ((midi - 69) / 12)
            row["pitch_hz"] = round(hz, 2)
            row["pitch_error_cents"] = round(1200 * math.log2(hz / expected), 1)
        rows.append(row)
    fields = ["engine", "scenario", "attack_rms_0_50ms",
              "body_rms_100_300ms", "tail_rms_500_1000ms", "peak",
              "clipped_samples", "max_sample_step", "attack_centroid_hz",
              "body_centroid_hz", "attack_distance_to_original",
              "body_distance_to_original", "pitch_hz", "pitch_error_cents"]
    with (folder / "metrics.csv").open("w", newline="") as result:
        writer = csv.DictWriter(result, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)
    for scenario in ("m60_lo", "m60_mid", "m60_hi", "poly4_mid", "poly4_hi"):
        left = raw["original_" + scenario]
        for engine in ("classic", "metal"):
            right = raw[engine + "_" + scenario]
            name = "compare_{}_{}".format(engine, scenario)
            write_pair(folder / (name + "_raw.wav"), left, right)
            left_rms = rms(left, 0, 150)
            right_rms = rms(right, 0, 150)
            target = min(left_rms, right_rms)
            write_pair(folder / (name + "_level.wav"), left, right,
                       target / left_rms, target / right_rms)
    print("analyzed", len(rows), "mono WAVs and made 20 stereo comparisons")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: analyze_plk2_20.py OUTPUT_DIRECTORY")
    main(sys.argv[1])
