#!/usr/bin/env python3
"""Small offline TIMBRE/COLOR audition for the recorded EBMB study.

Uses only previously rendered hybrid24 sequences. This is a sound-design
sketch, not a firmware DSP implementation or CPU measurement.
"""
import json
import math
import sys
import wave
from pathlib import Path

import numpy as np


RATE = 96000
NAMES = ("lately", "synth2", "clavisynth")


def read(path):
    with wave.open(str(path), "rb") as stream:
        assert (stream.getnchannels(), stream.getsampwidth(),
                stream.getframerate()) == (1, 2, RATE)
        return np.frombuffer(stream.readframes(stream.getnframes()),
                             dtype="<i2").astype(np.float64) / 32767.0


def write(path, data):
    pcm = np.clip(np.rint(data * 32767), -32768, 32767).astype("<i2")
    with wave.open(str(path), "wb") as stream:
        stream.setnchannels(1)
        stream.setsampwidth(2)
        stream.setframerate(RATE)
        stream.writeframes(pcm.tobytes())


def rms(x):
    return float(np.sqrt(np.mean(x * x)))


def lowpass(x):
    output = np.empty_like(x)
    state = 0.0
    for i, value in enumerate(x):
        state += 0.2 * (value - state)
        output[i] = state
    return output


def render(root):
    audio = {name: read(root / "rendered" / (name + "_136bpm_hybrid24.wav"))
             for name in NAMES}
    # Fixed level trims: source libraries differ greatly in level. No
    # compression, no note-dependent normalization, and source WAVs unchanged.
    target = 0.30
    bodies = {}
    for name in NAMES:
        note = read(root / "rendered" / (name + "_m36_hybrid24.wav"))
        bodies[name] = rms(note[int(0.1 * RATE):int(0.3 * RATE)])
    trims = {name: target / bodies[name] for name in NAMES}
    audio = {name: signal * trims[name] for name, signal in audio.items()}
    outputs = []
    for timbre, color in ((0, 50), (25, 50), (50, 0), (50, 50),
                          (50, 100), (75, 50), (100, 50)):
        if timbre <= 50:
            left, right = "lately", "synth2"
            amount = timbre / 50.0
        else:
            left, right = "synth2", "clavisynth"
            amount = (timbre - 50) / 50.0
        signal = (math.cos(amount * math.pi / 2) * audio[left] +
                  math.sin(amount * math.pi / 2) * audio[right])
        # COLOR explores spectral shading around an unchanged middle.
        dark = 0.25 * signal + 0.75 * lowpass(signal) if color < 50 else None
        aggressive = ((1.45 * signal - 0.30 * signal ** 3) * 0.93
                      if color > 50 else None)
        if color < 50:
            signal = dark * (1 - color / 50.0) + signal * color / 50.0
        elif color > 50:
            signal = signal * (1 - (color - 50) / 50.0) + (
                aggressive * (color - 50) / 50.0)
        # Static macro-setting trim, calculated offline. An MCU version could
        # use a tiny Q15 lookup; it would not measure or compress live audio.
        level_trim = min(1.25, max(0.75, target / max(rms(signal), 1e-9)))
        signal *= level_trim
        name = "macro_136bpm_t%03d_c%03d.wav" % (timbre, color)
        write(root / "rendered" / name, signal)
        outputs.append(dict(file=name, rms=rms(signal),
                            peak=float(np.max(np.abs(signal))),
                            clipped=int(np.count_nonzero(np.abs(signal) >= 1)),
                            level_trim=level_trim))
    (root / "macro_preview.json").write_text(json.dumps(
        {"static_trims": trims, "outputs": outputs}, indent=2) + "\n")
    print(json.dumps({"static_trims": trims, "outputs": outputs}, indent=2))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: ebmb_macro_preview.py OUTPUT_FOLDER")
    render(Path(sys.argv[1]))
