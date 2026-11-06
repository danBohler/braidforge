# PLK2 offline DSP prototype

This directory is deliberately outside the firmware makefile packages. The
prototype does not add a shape ID, alter the production PLUK path, or connect
to Settings, snapshots, SAVE, or the STM32 flash controller.

## DSP and controls

`plk2_dsp.h/.cc` provides four independent Karplus-Strong voices. The caller
supplies four states and 4 x 1,025-sample delay lines; the renderer allocates
nothing. A future integration must reuse Braids' existing state and delay
unions and add a compile-time size assertion.

- FIFO chooses which voice a new trigger replaces. TIMBRE/DAMP and COLOR/DECAY
  are latched on trigger, so control motion does not change a sounding voice.
- The newest voice follows pitch until another trigger takes over. That pitch
  is then held by the older voice.
- DAMP blends the unfiltered delay sample with a two-sample average. On the
  fixed-seed 220 Hz sweep, high-band energy above 11.025 kHz, measured from
  100–130 ms, fell from 36.8% at DAMP 0 to 0.0167% at DAMP 32767. DAMP also
  shortens the effective tail because the averaging filter removes energy.
- DECAY now maps to a nominal amplitude T60 from 40 ms to 10 s and converts
  that target to pitch-dependent per-loop feedback. A 65-entry Q15 table is
  interpolated in fixed point; calculation occurs at trigger time, outside
  `Render()`. DAMP still changes the effective T60, so this is a nominal
  control law, not a calibrated acoustic measurement.
- Four voices are summed before saturation. `SetMixGain()` supports gain
  comparisons; `Init()` defaults to Q15 11,626 (about -9 dB). There is no
  automatic compressor or limiter.
- Reusing an occupied voice crossfades its last contribution into the new
  excitation over 32 internal samples (64 output samples, about 0.67 ms at
  96 kHz). In the fixed-seed -9 dB steal test, the maximum step in the first 24 output
  samples was 1,780 counts with the transition, versus 5,958 without it. Later
  steps are comparable to the normal noisy pluck attack. This slightly rounds
  only stolen-note attacks; hardware listening is still required.

The decay sweep's 50 ms RMS at 220 Hz/DAMP 16384 was 1, 3,108, 3,622, 3,829,
and 3,923 for DECAY values 0, 8192, 16384, 24576, and 32767. At 1.5 s the
corresponding values were 1, 95, 315, 564, and 739. The sweep now uses the
control range progressively; the actual tail varies with DAMP, pitch, and
excitation.

## Level and trigger tests

ASan/UBSan harnesses rendered a simultaneous four-note chord, a 500 Hz trigger
sequence (one trigger every eight 24-sample blocks), and a synthetic one-trigger
per-block stress sequence. Triggers used DAMP 10000 and maximum DECAY. Counts
are exact full-scale output samples among 288,000 samples per three-second
run:

| Mix gain | Four-note chord | 500 Hz sequence | Per-block stress |
|---|---:|---:|---:|
| -6 dB, Q15 16384 | 6 (0.0021%) | 1,488 (0.517%) | 1,159 (0.402%) |
| -7.5 dB, Q15 13817 | 0 | 254 (0.0882%) | 147 (0.0510%) |
| -9 dB, Q15 11626 | 0 | 6 (0.0021%) | 7 (0.0024%) |

The synthetic one-per-block sequence is a stress input, not a statement that
the existing trigger path delivers every event. Fixed linear gain preserves
the attack envelope and prevents most clipping more transparently than an
automatic limiter. The -9 dB default is the conservative choice for a four
voice implementation; it lowers all output by 3 dB versus -6 dB. The rare
remaining peaks are still hard-clipped at full scale. Do not add a compressor
unless listening shows those rare peaks are objectionable.

Stealing changes the maximum sample step, but the new string's excitation is
also intentionally noisy. A short crossfade reduced the immediate jump
compared with no trigger; it does not claim to remove all high-frequency
attack steps. A longer global fade reduced peaks further but softened every
steal and interacted poorly with dense triggers, so it was not kept.

## Original TRIG path

The input pin is sampled for a rising edge in every TIM1 update at 96 kHz.
Pulses shorter than one sample interval can be missed depending on phase. The
first `TriggerEventLatch` is a one-bit pending flag. The pipelined ADC scans
four channels over twelve TIM1 updates, so the ISR consumes that flag about
every 125 us; multiple edges before consumption collapse to one. A second
one-bit latch carries delayed events to `RenderBlock()`, which consumes it
once before rendering a block. Events can collapse again if the producer posts
more than once before the renderer consumes the flag. The 24-sample block spans
250 us, but renderer scheduling and load determine its actual event capacity.
The 500 Hz and one-per-block tests call the prototype directly and do not
validate this firmware handoff. No trigger queue or hardware behavior was
changed.

## PLUK comparison and WAVs

Stereo comparison files use the left channel for PLK2 and the right for the
original PLUK. Both use the same trigger times and requested pitches; the
normalized control numbers are equal, but PLUK's COLOR controls pluck width
and do not implement the PLK2 DECAY law. They are therefore useful for
listening, not an equivalence test. The four-note file also shows PLUK's
three-voice FIFO against PLK2's four voices. PCM is unnormalized so level
differences remain audible.

All generated files are 96 kHz signed 16-bit PCM:

- `plk2_gain_500hz_m6_vs_m75.wav`: left -6 dB, right -7.5 dB.
- `plk2_gain_500hz_m75_vs_m9.wav`: left -7.5 dB, right -9 dB.
- `plk2_gain_4khz_m6_vs_m75.wav`: left -6 dB, right -7.5 dB.
- `plk2_gain_4khz_m75_vs_m9.wav`: left -7.5 dB, right -9 dB.
- `plk2_voice_steal_m9_vs_no_steal.wav`: left steals voice five, right has
  the same prior notes without the fifth trigger.
- `plk2_damp_sweep.wav`: five two-second segments, DAMP 0/8192/16384/24576/
  32767; DECAY max.
- `plk2_decay_sweep.wav`: five two-second segments, DECAY 0/8192/16384/24576/
  32767; DAMP 16384.
- `plk2_pluk_three_notes.wav` and `plk2_pluk_four_note_steal.wav`: PLK2 left,
  original PLUK right.

The previous fixed-seed single-note sweep measured fundamental-region peaks
55.66, 111.33, 219.73, 439.45, 881.84, and 1,769.53 Hz at targets 55, 110,
220, 440, 880, and 1,760 Hz (2.93 Hz FFT bins). In the four-note comparison,
the measured peaks for the retained 146.832, 196, 220, and 261.626 Hz notes
were 146.832, 196, 220, and 261.626 Hz within the 2.93 Hz bin resolution. The
oldest note follows the latest pitch until the next trigger, per design.

## 06C.4 catch-up bound, validation, and ARM cost

The delay-line catch-up loop is in `Plk2Dsp::Render()`. It advances
`write_ptr` until it reaches the phase-derived `read_ptr`, applying DAMP and
DECAY to each skipped delay cell. The original `voice->size` guard looked like
it permitted 1,024 iterations, but a ring walk reaches any distinct target in
at most `size - 1` steps; reaching `size` without equality is impossible while
`mask == size - 1` and the state is coherent.

Normal API states have a much smaller bound. `Trigger()` right-shifts the
initial phase increment until it is at most 2^23, chooses `size = 1024 >>
shift`, and initializes phase and write position to zero. Later pitch updates
are capped at twice the trigger increment. In delay-cell units, one phase step
is therefore less than five cells. The first feedback sample also starts with
a fixed read offset of two cells, so it can require at most six writes. DAMP,
DECAY, and the number of sounding voices do not change this bound.

The prototype now computes the modular pointer distance first, rejects a
required distance above six before touching delay samples, and processes exactly
that many cells. This preserves normal PCM and bounds work without truncating
the musical delay.

ASan/UBSan instrumentation counted catch-up writes in several runs:

| Scenario | Maximum writes per voice/sample | All voices/sample | Maximum writes/block |
|---|---:|---:|---:|
| Single voice, 20 Hz–20 kHz, DECAY min/max | 4 | 4 | 24 |
| Four voices, pitch jumps and repeated triggers, 50,000 blocks | 5 | 12 | 125 |
| One trigger every block, 10,000 blocks | 4 | 4 | 10 |
| Four voices seeded at reachable phase boundaries | 5 | 20 | 196 |
| Four voices at first feedback sample together | 6 | 24 | 200 |

A further one-voice run crossed 4,194,304 internal samples (about 87.4 seconds
at 48 kHz) at a near-boundary increment. It observed the six-write startup
sample and the five-write phase-boundary case. The startup count includes the
initial read offset; later phase steps remain below five writes.

A conservative block bound follows from the same invariant. A 24-output-sample
render call contains 12 internal samples. Each already-running voice can
advance at most 49 cells in that interval; a voice beginning feedback in that
block can write at most 50 because of the initial two-cell offset. Four voices
therefore require no more than 200 catch-up writes in a block for valid states.
The explicit six-per-sample guard also gives an absolute defensive ceiling of
288 iterations per block if state is corrupted; the renderer then reports
failure instead of continuing a long ring walk.

The tested steady and pitch-jump PCM streams are bit-identical before and after
the guard. SHA-256 values for the two deterministic host comparisons were
`b76f4d0892afa57b97a0b68afefd2b6ead298b3ab0f2a390cb90275489ab3fa5` and
`c04fb4b7a6d1412dc889f128bb116991263e4d6f0ab6952a37fbcd547483c92a`.
Boundary tests for shift values 1–7 and the four-voice boundary case also
completed without the guard rejecting valid states. Tests were temporary and
were removed after execution.

ARM GCC 4.8.3 (`-O2 -mcpu=cortex-m3 -mthumb`) object comparison:

| Measure | Before | After |
|---|---:|---:|
| `Render` function section | 576 B | 560 B |
| Executable function sections | 1,228 B | 1,212 B |
| `.rodata` decay table | 132 B | 132 B |
| `.ARM.exidx` | 96 B | 96 B |
| `.data` / `.bss` | 0 / 0 B | 0 / 0 B |
| GCC `Render` stack frame | 72 B | 64 B |

The generated Thumb assembly computes modular pointer distance, rejects a
count above six before writing delay cells, and uses that count for a bounded
loop. This is an object-level estimate, not a final application link or a cycle
measurement. The loop body still has multiple halfword loads, two multiplies,
filtering, feedback, clipping, and branches. At the 200-write valid block bound,
that is roughly 4,000–5,000 executed loop instructions plus the rest of
four-voice rendering; instruction
count cannot be equated to Cortex-M3 cycles. Flash wait states, memory timing,
interrupts, and the complete integration path remain unmeasured.

`Plk2VoiceState` remains 48 B each (192 B for four), `Plk2Dsp` is 28 B, four
delay lines use 8,200 B, and the 24-sample output buffer uses 48 B. The new
bound adds no persistent RAM and reduces the measured `Render` stack frame by
8 B. The 64-byte function frame is not a whole-firmware stack guarantee.

The original PLUK code is unchanged. The inherited UBSan signed-overflow
report at `stmlib/utils/dsp.h:128:23` from earlier PLUK testing is separate
from this prototype. No STM32 cycle counter or physical audio path was used.
The measured iteration bound is ready for controlled STM32 cycle measurement,
but it does not establish real-time safety on the 72 MHz target.

## PLK2 Metal 2.1: recorded excitation (offline only)

`plk2_21_dsp.cc/.h` contains two experiments that share PLK2's existing four
delay lines: recorded excitation inside the Karplus–Strong line and a short
output transient over Metal 2.0. `render_plk2_21.cc` and
`analyze_plk2_21.py` produce and compare WAVs. They are excluded from the
firmware makefile. No installable image is generated.

The two PCM8 tables in `plk2_21_sample.h` are derived from [VCSL Concert Harp
KSHarp_C3_mf3.wav](https://github.com/sgossner/VCSL/blob/c1ea7bcc3c7309650ab0da9d15c9cd1fbc4a4c7e/Chordophones/Composite%20Chordophones/Concert%20Harp/KSHarp_C3_mf3.wav)
and [VCSL Dan Tranh C#3 ff](https://github.com/sgossner/VCSL/blob/c1ea7bcc3c7309650ab0da9d15c9cd1fbc4a4c7e/Chordophones/Zithers/Dan%20Tranh/Normal/C%233_ff_1.wav).
VCSL identifies the collection as [CC0](https://github.com/sgossner/VCSL/blob/c1ea7bcc3c7309650ab0da9d15c9cd1fbc4a4c7e/LICENSE).
The source hashes are embedded in the generated header; the unmodified
recordings stay outside this repository. Regenerate the tables with
`generate_plk2_21_sample.py HARP.wav ZITHER.wav plk2_21_sample.h` using Python,
NumPy and FFmpeg.

The free [2hp Pluck Ableton pack](https://thevelvetshadow.gumroad.com/l/LP012)
does not publish a clear redistribution permission on its public page. Its
audio was not downloaded or incorporated. These experiments are not claimed
to reproduce the 2hp module's sound.
