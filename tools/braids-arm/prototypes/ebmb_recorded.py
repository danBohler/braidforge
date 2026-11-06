#!/usr/bin/env python3
"""Offline EBMB sample/wavetable/hybrid study. Never linked into firmware.

Requires NumPy and ffmpeg. Original recordings live outside the repository.
All compact resources are signed PCM8 bytes with no normalization.
"""
import csv
import json
import math
import subprocess
import sys
import wave
from pathlib import Path

import numpy as np


RATE = 96000
SECONDS = 2
ATTACK_SECONDS = 0.048
FADE_START = 0.036
ROOT_NOTE = 36
ROOT_HZ = 440.0 * 2.0 ** ((ROOT_NOTE - 69) / 12.0)

SOURCES = {
    "lately": {36: "lately/samples/C2.wav", 48: "lately/samples/C3.wav",
                 60: "lately/samples/C4.wav"},
    "synth2": {36: "synth2/wav_release/SynthBass2 SFZ+WAV-20210405/samples/C2.wav",
                  48: "synth2/wav_release/SynthBass2 SFZ+WAV-20210405/samples/C3.wav",
                  60: "synth2/wav_release/SynthBass2 SFZ+WAV-20210405/samples/C4.wav"},
    # VCSL's own note says its Clavisynth samples sound an octave above the
    # filename. C1 therefore has the measured pitch of MIDI 36 (C2).
    "clavisynth": {36: "clavisynth/Electrophones/TX81Z/Clavisynth/Clavisynth_C1_vl3.wav",
                    48: "clavisynth/Electrophones/TX81Z/Clavisynth/Clavisynth_C2_vl3.wav",
                    60: "clavisynth/Electrophones/TX81Z/Clavisynth/Clavisynth_C3_vl3.wav"},
}
CYCLES = {"lately": 2, "synth2": 2, "clavisynth": 1}


def decode(path, rate=RATE):
    command = ["ffmpeg", "-v", "error", "-i", str(path), "-ac", "1",
               "-ar", str(rate), "-f", "f32le", "-"]
    payload = subprocess.check_output(command)
    return np.frombuffer(payload, dtype="<f4").astype(np.float64)


def rms(x):
    return float(np.sqrt(np.mean(np.asarray(x) ** 2))) if len(x) else 0.0


def pcm8_encode(signal):
    # Per-resource scale uses the available 8-bit range. Its inverse is used
    # at playback, so the acoustic amplitude is unchanged (not normalized).
    peak = float(np.max(np.abs(signal)))
    encode_gain = min(16.0, 0.98 / max(peak, 1e-9))
    pcm = np.clip(np.rint(signal * encode_gain * 127), -128, 127).astype("i1")
    return pcm, 1.0 / encode_gain


def write_wav(path, signal):
    pcm = np.clip(np.rint(np.asarray(signal) * 32767), -32768, 32767).astype("<i2")
    with wave.open(str(path), "wb") as stream:
        stream.setnchannels(1)
        stream.setsampwidth(2)
        stream.setframerate(RATE)
        stream.writeframes(pcm.tobytes())


def estimate_period(source, cycles):
    # Source is MIDI 36. The autocorrelation window avoids the very first hit.
    start = int(0.16 * RATE)
    frame = source[start:start + int(0.12 * RATE)]
    frame = frame - np.mean(frame)
    nominal = cycles * RATE / ROOT_HZ
    lo, hi = int(nominal * 0.985), int(nominal * 1.015)
    scores = [np.dot(frame[:-lag], frame[lag:]) for lag in range(lo, hi + 1)]
    lag = lo + int(np.argmax(scores))
    if lo < lag < hi:
        left, mid, right = scores[lag - lo - 1:lag - lo + 2]
        denominator = left - 2 * mid + right
        if denominator:
            lag += 0.5 * (left - right) / denominator
    return float(lag) / cycles


def extract_table(source, period, cycles):
    # Find a positive-going zero crossing around 180 ms where adjacent cycles
    # differ least, then average three cycles to suppress slow envelope motion.
    crossings = np.flatnonzero((source[:-1] <= 0) & (source[1:] > 0))
    crossings = crossings[(crossings >= int(0.14 * RATE)) &
                          (crossings <= int(0.23 * RATE))]
    if not len(crossings):
        raise ValueError("no suitable table crossing")
    table_size = 256 * cycles
    span = period * cycles
    grid = np.arange(table_size) * span / table_size
    score = []
    for start in crossings:
        first = np.interp(start + grid, np.arange(len(source)), source)
        second = np.interp(start + span + grid, np.arange(len(source)), source)
        score.append(rms(first - second) / max(rms(first), 1e-6) +
                     abs(start / RATE - 0.18) * 0.5)
    start = int(crossings[int(np.argmin(score))])
    windows = [np.interp(start + j * span + grid,
                         np.arange(len(source)), source) for j in range(3)]
    average = 0.5 * windows[0] + 0.3 * windows[1] + 0.2 * windows[2]
    pcm8, decode_gain = pcm8_encode(average)
    return pcm8, decode_gain, start / RATE, float(np.min(score))


def table_play(table, note, samples, offset=0, decode_gain=1.0):
    cycles = len(table) // 256
    phase = (np.arange(samples, dtype=np.float64) *
             (ROOT_HZ * (2 ** ((note - ROOT_NOTE) / 12)) / RATE) *
             (len(table) / cycles) + offset)
    base = np.floor(phase).astype(np.int64)
    fraction = phase - base
    a = table[base % len(table)].astype(np.float64) / 127.0
    b = table[(base + 1) % len(table)].astype(np.float64) / 127.0
    return (a + (b - a) * fraction) * decode_gain


def attack_pcm8(path, target_rate):
    source = decode(path, target_rate)
    count = int(round(ATTACK_SECONDS * target_rate))
    pcm, gain = pcm8_encode(source[:count])
    return pcm, gain, source[:count]


def attack_play(pcm8, target_rate, note, samples, decode_gain):
    ratio = 2 ** ((note - ROOT_NOTE) / 12)
    position = np.arange(samples) * target_rate * ratio / RATE
    # A final zero sample prevents reading past the end during the blend.
    values = np.append(pcm8.astype(np.float64), 0.0) / 127.0
    return np.interp(position, np.arange(len(values)), values,
                     left=0.0, right=0.0) * decode_gain


def align_table(source, table, table_gain):
    start = int(FADE_START * RATE)
    end = int(ATTACK_SECONDS * RATE)
    wanted = source[start:end]
    # Choose one fixed phase at the splice. This is done offline, never in DSP.
    best_phase, best_score = 0, -float("inf")
    for phase in range(len(table)):
        part = table_play(table, ROOT_NOTE, end, phase, table_gain)[start:end]
        score = float(np.dot(wanted, part)) / max(rms(part), 1e-8)
        if score > best_score:
            best_score, best_phase = score, phase
    body_start, body_end = int(0.1 * RATE), int(0.25 * RATE)
    wave_part = table_play(table, ROOT_NOTE, body_end, best_phase,
                           table_gain)[body_start:body_end]
    # A small static match to the source's early body prevents a level hole
    # after the 48 ms attack. No per-note or dynamic normalization is used.
    gain = min(1.25, max(0.85,
               rms(source[body_start:body_end]) / max(rms(wave_part), 1e-8)))
    return best_phase, gain


def hybrid(table, table_gain, attack, attack_gain, attack_rate, note,
           phase, splice_gain, seconds=SECONDS):
    size = int(seconds * RATE)
    ratio = 2 ** ((note - ROOT_NOTE) / 12)
    source_time = np.arange(size) / RATE * ratio
    attack_signal = attack_play(attack, attack_rate, note, size, attack_gain)
    body = table_play(table, note, size, phase, table_gain) * splice_gain
    blend = np.clip((source_time - FADE_START) /
                    (ATTACK_SECONDS - FADE_START), 0, 1)
    return attack_signal * (1 - blend) + body * blend


def source_reference(source, note, seconds=SECONDS):
    size = int(seconds * RATE)
    position = np.arange(size) * (2 ** ((note - ROOT_NOTE) / 12))
    return np.interp(position, np.arange(len(source)), source,
                     left=0.0, right=0.0)


def metrics(data):
    attack = data[:int(0.05 * RATE)]
    body = data[int(0.1 * RATE):int(0.3 * RATE)]
    tail = data[int(0.7 * RATE):int(1.0 * RATE)]
    peak = float(np.max(np.abs(data)))
    return dict(attack_rms=rms(attack), body_rms=rms(body), tail_rms=rms(tail),
                peak=peak, clipped_samples=int(np.count_nonzero(np.abs(data) >= 1)),
                max_step=float(np.max(np.abs(np.diff(data)))))


def sequence(source, table, table_gain, attack16, gain16, attack24, gain24,
             phase, splice_gain, kind):
    # One-note-at-a-time 16-step EBM phrase, 136 BPM, eighth-note spacing.
    notes = [36, 36, 48, 36, 43, 36, 48, 60,
             36, 36, 48, 43, 41, 43, 48, 36]
    step = 60.0 / 136 / 2
    size = int(step * RATE)
    parts = []
    for note in notes:
        if kind == "reference":
            # For exact C notes use the source recording at that pitch. For
            # other pitches, transpose the nearest available C recording.
            root = min((36, 48, 60), key=lambda x: abs(x - note))
            signal = source_reference(source[root], note - root + ROOT_NOTE,
                                      step)
        elif kind == "wavetable":
            signal = table_play(table, note, size, decode_gain=table_gain)
        elif kind == "hybrid16":
            signal = hybrid(table, table_gain, attack16, gain16, 16000,
                            note, phase, splice_gain, step)
        else:
            signal = hybrid(table, table_gain, attack24, gain24, 24000,
                            note, phase, splice_gain, step)
        signal = signal[:size].copy()
        # A 3 ms release avoids sequence-boundary clicks on monophonic steals.
        fade = min(len(signal), int(0.003 * RATE))
        signal[-fade:] *= np.linspace(1, 0, fade)
        parts.append(signal)
    return np.concatenate(parts)


def load_reference(path):
    return decode(path)


def main(output):
    originals = output / "originals"
    rendered = output / "rendered"
    resources = output / "resources"
    rendered.mkdir(parents=True, exist_ok=True)
    resources.mkdir(parents=True, exist_ok=True)
    details = {}
    rows = []
    for name, mapping in SOURCES.items():
        recordings = {note: load_reference(originals / rel)
                      for note, rel in mapping.items()}
        root = recordings[36]
        cycles = CYCLES[name]
        period = estimate_period(root, cycles)
        table, table_gain, table_start, table_score = extract_table(root, period, cycles)
        attack16, gain16, float16 = attack_pcm8(originals / mapping[36], 16000)
        attack24, gain24, float24 = attack_pcm8(originals / mapping[36], 24000)
        phase, gain = align_table(root, table, table_gain)
        (resources / (name + "_wave%d.pcm8" % len(table))).write_bytes(table.tobytes())
        (resources / (name + "_attack16.pcm8")).write_bytes(attack16.tobytes())
        (resources / (name + "_attack24.pcm8")).write_bytes(attack24.tobytes())
        info = dict(source_root=mapping[36], measured_root_hz=RATE / period,
                    loop_cycles=cycles, table_bytes=len(table),
                    table_decode_gain=table_gain, attack16_decode_gain=gain16,
                    attack24_decode_gain=gain24,
                    cycle_start_seconds=table_start, adjacent_cycle_score=table_score,
                    table_seam_pcm8=int(table[0]) - int(table[-1]),
                    splice_phase_index=phase, splice_gain=gain,
                    # Four 16-bit constants: table/attack decode gains,
                    # splice gain and phase index. Excludes DSP code.
                    resource_bytes_16k=len(table) + len(attack16) + 8,
                    resource_bytes_24k=len(table) + len(attack24) + 8)
        details[name] = info
        for note in (36, 48, 60):
            results = {
                "reference": recordings[note][:SECONDS * RATE],
                "wavetable": table_play(table, note, SECONDS * RATE,
                                        decode_gain=table_gain),
                "hybrid16": hybrid(table, table_gain, attack16, gain16,
                                   16000, note, phase, gain),
                "hybrid24": hybrid(table, table_gain, attack24, gain24,
                                   24000, note, phase, gain),
            }
            for kind, audio in results.items():
                wav_name = "%s_m%02d_%s.wav" % (name, note, kind)
                write_wav(rendered / wav_name, audio)
                rows.append(dict(file=wav_name, source=name, note=note,
                                 technique=kind, **metrics(audio)))
        for kind in ("reference", "wavetable", "hybrid16", "hybrid24"):
            audio = sequence(recordings, table, table_gain, attack16, gain16,
                             attack24, gain24, phase, gain, kind)
            wav_name = "%s_136bpm_%s.wav" % (name, kind)
            write_wav(rendered / wav_name, audio)
            rows.append(dict(file=wav_name, source=name, note="sequence",
                             technique=kind, **metrics(audio)))
        for rate, attack, attack_gain, before_quant in (
                (16000, attack16, gain16, float16),
                (24000, attack24, gain24, float24)):
            original = root[:int(ATTACK_SECONDS * RATE)]
            reproduced = attack_play(attack, rate, 36, len(original), attack_gain)
            source_position = np.arange(len(original)) * rate / RATE
            resampled_only = np.interp(
                source_position, np.arange(len(before_quant)), before_quant)
            # Evaluate the first 36 ms, before the terminal attack sample.
            window = int(FADE_START * RATE)
            info["rate_%dk_snr_db" % (rate // 1000)] = 20 * math.log10(
                rms(original[:window]) /
                max(rms(original[:window] - resampled_only[:window]), 1e-12))
            info["pcm8_%dk_quantization_snr_db" % (rate // 1000)] = (
                20 * math.log10(rms(resampled_only[:window]) /
                max(rms(resampled_only[:window] - reproduced[:window]), 1e-12)))
            info["combined_%dk_snr_db" % (rate // 1000)] = (
                20 * math.log10(rms(original[:window]) /
                max(rms(original[:window] - reproduced[:window]), 1e-12)))
            write_wav(rendered / ("%s_m36_attack_pcm8_%dk.wav" %
                                  (name, rate // 1000)), reproduced)
    with (output / "metrics.csv").open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    (output / "prototype_manifest.json").write_text(
        json.dumps(details, indent=2) + "\n")
    print(json.dumps(details, indent=2))
    print("WAVs:", len(list(rendered.glob("*.wav"))))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: ebmb_recorded.py OUTPUT_FOLDER")
    main(Path(sys.argv[1]))
