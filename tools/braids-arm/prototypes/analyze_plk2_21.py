#!/usr/bin/env python3
"""Measure PLK2 2.1 renders and prepare raw/level-matched listening pairs."""

import csv
import sys
import wave
from pathlib import Path

import numpy as np


RATE = 96000
ENGINES = ("original", "classic", "metal", "sample", "hybrid")


def read(path):
    with wave.open(str(path), "rb") as wav:
        assert (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) == (1, 2, RATE)
        return np.frombuffer(wav.readframes(wav.getnframes()), dtype="<i2").astype(np.float64)


def rms(x):
    return float(np.sqrt(np.mean(x * x)))


def write_stereo(path, left, right):
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(2)
        wav.setsampwidth(2)
        wav.setframerate(RATE)
        stereo = np.column_stack((left, right)).astype("<i2")
        wav.writeframes(stereo.tobytes())


def write_mono(path, signal):
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(RATE)
        wav.writeframes(np.rint(signal).astype("<i2").tobytes())


def main(folder):
    folder = Path(folder)
    scenarios = sorted({p.stem.split("_", 1)[1]
                        for p in folder.glob("original_*.wav")})
    rows = []
    for scenario in scenarios:
        audio = {engine: read(folder / (engine + "_" + scenario + ".wav"))
                 for engine in ENGINES}
        assert len({len(x) for x in audio.values()}) == 1
        for engine, x in audio.items():
            row = {
                "scenario": scenario,
                "engine": engine,
                "attack_rms_0_50ms": round(rms(x[:4800]), 1),
                "body_rms_100_300ms": round(rms(x[9600:28800]), 1),
                "tail_rms_500_1000ms": round(rms(x[48000:96000]), 1),
                "peak": int(np.max(np.abs(x))),
                "clipped_samples": int(np.count_nonzero(np.abs(x) >= 32767)),
                "max_step": int(np.max(np.abs(np.diff(x)))),
            }
            rows.append(row)
        for engine in ("sample", "hybrid"):
            a, b = audio["metal"], audio[engine]
            write_stereo(folder / ("compare_" + scenario + "_metal_vs_" + engine + "_raw.wav"),
                         a, b)
            attack_a, attack_b = rms(a[:14400]), rms(b[:14400])
            target = min(attack_a, attack_b)
            gains = [target / max(1, attack_a), target / max(1, attack_b)]
            write_stereo(folder / ("compare_" + scenario + "_metal_vs_" + engine + "_level.wav"),
                         np.rint(a * gains[0]), np.rint(b * gains[1]))
        if scenario in ("m36_mid", "m60_mid", "m84_mid", "poly4_mid"):
            silence = np.zeros(RATE // 8)
            attack = {engine: rms(x[:14400]) for engine, x in audio.items()}
            target = min(attack.values())
            for matched in (False, True):
                parts = []
                for engine in ENGINES:
                    gain = target / max(1, attack[engine]) if matched else 1
                    parts.extend((np.rint(audio[engine] * gain), silence))
                suffix = "level" if matched else "raw"
                write_mono(folder / ("listen_" + scenario + "_" + suffix + ".wav"),
                           np.concatenate(parts))
    with (folder / "metrics.csv").open("w", newline="") as output:
        writer = csv.DictWriter(output, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    print(len(rows), "measured renders;", 4 * len(scenarios),
          "stereo listening pairs; 8 montages")


if __name__ == "__main__":
    main(sys.argv[1])
