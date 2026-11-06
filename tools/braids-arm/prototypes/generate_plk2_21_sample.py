#!/usr/bin/env python3
"""Derive compact CC0 harp/zither excitations for offline PLK2 2.1.

Inputs are unmodified VCSL WAVs stored outside this repository. The generated
tables are PCM8 in flash; no original recording is copied into the repository.
"""

import argparse
import hashlib
import subprocess
from pathlib import Path

import numpy as np


def make_table(source, offset):
    audio = np.frombuffer(subprocess.check_output([
        "ffmpeg", "-v", "error", "-i", str(source), "-ac", "1",
        "-ar", "48000", "-f", "f32le", "pipe:1"]), dtype="<f4")
    start = int(offset * 48000)
    segment = audio[start:start + 256].astype(np.float64)
    smooth = np.convolve(segment, np.ones(65) / 65, mode="same")
    transient = segment - smooth
    envelope = np.ones(256)
    envelope[:8] = np.arange(8) / 8
    envelope[-32:] = np.arange(32, 0, -1) / 32
    transient *= envelope
    peak = np.max(np.abs(transient))
    if peak <= 0:
        raise ValueError("empty source transient")
    samples = np.clip(np.rint(transient / peak * 112), -127, 127).astype(np.int8)
    return samples


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("harp", type=Path)
    parser.add_argument("zither", type=Path)
    parser.add_argument("header", type=Path)
    args = parser.parse_args()
    harp_hash = hashlib.sha256(args.harp.read_bytes()).hexdigest()
    zither_hash = hashlib.sha256(args.zither.read_bytes()).hexdigest()
    harp = make_table(args.harp, .024)
    zither = make_table(args.zither, .005)
    lines = [
        "// Derived from VCSL Concert Harp and Dan Tranh recordings (CC0).",
        "// Harp SHA-256: " + harp_hash,
        "// Zither SHA-256: " + zither_hash,
        "// Mono 48 kHz, offsets 24/5 ms, 256 samples, 65-tap high-pass, PCM8.",
        "#ifndef BRAIDS_PROTOTYPE_PLK2_21_SAMPLE_H_",
        "#define BRAIDS_PROTOTYPE_PLK2_21_SAMPLE_H_",
        "#include <stdint.h>",
        "namespace braids_prototype {",
    ]
    for name, samples in (("kHarpTransient", harp), ("kZitherTransient", zither)):
        lines.append("static const int8_t " + name + "[256] = {")
        for at in range(0, 256, 16):
            lines.append("  " + ", ".join(str(int(v)) for v in samples[at:at + 16]) + ",")
        lines.append("};")
    lines += ["}  // namespace braids_prototype", "#endif"]
    args.header.write_text("\n".join(lines) + "\n")
    print("harp_sha256", harp_hash, "zither_sha256", zither_hash,
          "table_peaks", int(max(abs(harp))), int(max(abs(zither))))


if __name__ == "__main__":
    main()
