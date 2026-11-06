#!/usr/bin/env python3
"""Offline A/B of the rejected EBMB prototypes and recorded-source variants."""
import sys
import wave
from pathlib import Path

import numpy as np


RATE = 96000
PAIRS = (("solid", "lately"), ("cmi", "synth2"),
         ("industrial", "clavisynth"))


def read(path):
    with wave.open(str(path), "rb") as stream:
        assert (stream.getnchannels(), stream.getsampwidth(),
                stream.getframerate()) == (1, 2, RATE)
        return np.frombuffer(stream.readframes(stream.getnframes()),
                             dtype="<i2").astype(np.float64)


def rms(x):
    return float(np.sqrt(np.mean(x * x)))


def write(path, a, b):
    count = min(len(a), len(b))
    stereo = np.column_stack((a[:count], b[:count]))
    payload = np.clip(np.rint(stereo), -32768, 32767).astype("<i2")
    with wave.open(str(path), "wb") as stream:
        stream.setnchannels(2)
        stream.setsampwidth(2)
        stream.setframerate(RATE)
        stream.writeframes(payload.tobytes())


def main(old, new):
    output = new / "rendered"
    for old_name, new_name in PAIRS:
        a = read(old / (old_name + "_m48_mid.wav"))
        b = read(output / (new_name + "_m48_hybrid24.wav"))
        stem = "compare_old_%s_vs_%s_m48" % (old_name, new_name)
        write(output / (stem + "_raw.wav"), a, b)
        window = int(0.08 * RATE)
        a_rms, b_rms = rms(a[:window]), rms(b[:window])
        target = min(a_rms, b_rms)
        write(output / (stem + "_level.wav"),
              a * target / max(a_rms, 1e-9),
              b * target / max(b_rms, 1e-9))
    print("6 stereo comparisons: rejected prototype left, recorded hybrid right")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("usage: ebmb_compare_legacy.py OLD_FOLDER NEW_FOLDER")
    main(Path(sys.argv[1]), Path(sys.argv[2]))
