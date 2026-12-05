# BRAIDFORGE — Shape guide

This guide covers the **31 shapes available in the selector in BRAIDFORGE v1.0.0 and the v1.0.1 candidate**. It does not list reserved, hidden, retired or internal firmware slots. The shape IDs shown here are the stable IDs of the selectable algorithms.

Choose `SHAP` on the main pages, click, and turn the encoder to try these voices. TIMBRE and COLOR are invitations to explore: start near the middle, listen, and add CV when you find a useful region. The [user guide](USER_GUIDE.md) covers navigation and saving your discoveries.

## Names on the display

The “Algorithm name” column uses readable names for the sound. Braids’ original display uses custom waveform glyphs that GitHub cannot render as ordinary text, so this guide describes those glyphs instead of showing raw byte escapes. New BRAIDFORGE engines use the short labels shown below. The descriptive names are not additional selectable shapes.

TIMBRE and COLOR are macro controls whose jobs vary by shape. CV follows the corresponding macro input. TRIG is an event: depending on the engine it may articulate a note or reset phase. It is not a universal sustained gate.

## Classic waveforms

| ID | Algorithm name | Display label | Synthesis and character | TIMBRE | COLOR | TRIG |
|---:|---|---|---|---|---|---|
| 0 | CSAW | `CSAW` | Analogue-style saw with a pulse-derived component. | Main waveform parameter. | Auxiliary waveform and pulse-oscillator pitch offset. | Oscillator sync. |
| 1 | MORPH | `^ + waveform glyphs + _` | Morphing analogue-wave stages with filter and overdrive. | Selects the waveform stages. | Low-pass cutoff and progressively blended overdrive. | Oscillator sync. |
| 2 | SAW_SQUARE | `Saw-to-square glyph sequence` | Variable saw blended with square. | Main waveform/pulse-width parameter. | Saw-to-square balance. | Oscillator sync. |
| 3 | FOLD | `FOLD` | Sine/triangle voice with wavefolding. | Fold amount. | Sine-to-triangle balance. | Oscillator sync. |

## Sub oscillators and sync

| ID | Algorithm name | Display label | Synthesis and character | TIMBRE | COLOR | TRIG |
|---:|---|---|---|---|---|---|
| 5 | SQUARE_SUB | `SUB + square glyph` | Square oscillator with a sub oscillator. | Pulse width. | Sub level and octave; midpoint minimises the sub blend. | Oscillator sync. |
| 6 | SAW_SUB | `SUB + saw glyph` | Variable saw with a sub oscillator. | Variable-saw shape. | Sub level and octave; midpoint minimises the sub blend. | Oscillator sync. |
| 7 | SQUARE_SYNC | `SYN + square glyph` | Hard-synced square oscillator pair. | Sync-oscillator pitch offset. | Main/sync balance. | Resets/synchronises oscillator phase. |
| 8 | SAW_SYNC | `SYN + saw glyph` | Hard-synced saw oscillator pair. | Sync-oscillator pitch offset. | Main/sync balance. | Resets/synchronises oscillator phase. |

## Multiple oscillators

| ID | Algorithm name | Display label | Synthesis and character | TIMBRE | COLOR | TRIG |
|---:|---|---|---|---|---|---|
| 9 | TRIPLE_SAW | `Saw glyph ×3` | Three saw oscillators for broad intervals and dense tones. | First interval-table coordinate. | Second interval-table coordinate. | Oscillator sync. |
| 10 | TRIPLE_SQUARE | `Square glyph ×3` | Three square oscillators with interval movement. | First interval-table coordinate. | Second interval-table coordinate. | Oscillator sync. |
| 11 | TRIPLE_TRIANGLE | `Triangle glyph ×3` | Three triangle oscillators with a softer, blended edge. | First interval-table coordinate. | Second interval-table coordinate. | Oscillator sync. |
| 12 | TRIPLE_SINE | `SIx3` | Three sine oscillators for clear interval combinations. | First interval-table coordinate. | Second interval-table coordinate. | Oscillator sync. |
| 13 | TRIPLE_RING_MOD | `RING` | Three sine phases combined through ring modulation. | First modulator pitch offset. | Second modulator pitch offset. | Oscillator sync. |
| 14 | SAW_SWARM | `Alternating saw glyphs` | Detuned saw swarm with high-pass filtering. | Oscillator spread and detune. | High-pass spectral shaping. | Oscillator sync. |
| 15 | SAW_COMB | `Saw/comb glyph sequence` | Saw processed through the comb path. | Comb pitch shift. | Bipolar comb resonance. | Oscillator sync. |

## Resonant, additive and FM

| ID | Algorithm name | Display label | Synthesis and character | TIMBRE | COLOR | TRIG |
|---:|---|---|---|---|---|---|
| 18 | ZDRV | `ZDRV` | Resonant phase-distortion voice with BRAIDFORGE ring modulation. | Bipolar resonant-peak sweep around pitch. | Resonance shaping and a linear blend of ring modulation at 1.618034× the fundamental; minimum preserves the base voice. | Oscillator sync. |
| 24 | HARM | `HARM` | Twelve-partial additive spectrum. | Position of the main spectral peak. | Spectral width and secondary-peak amount. | Oscillator sync. |
| 25 | FM | `FM` | Sine phase modulation. | Modulation depth. | Modulator pitch/ratio. | Oscillator sync. |
| 26 | FBFM | `FBFM` | Feedback phase modulation with an unstable edge. | Feedback modulation depth. | Modulator pitch and high-register attenuation interaction. | Oscillator sync. |
| 27 | WTFM | `WTFM` | Chaotic feedback phase modulation. | Chaotic modulation depth. | Modulator pitch/ratio. | Oscillator sync. |

## Physical modelling and percussion

| ID | Algorithm name | Display label | Synthesis and character | TIMBRE | COLOR | TRIG |
|---:|---|---|---|---|---|---|
| 28 | PLUK | `PLUK` | Stochastic, lossy delay-line pluck. | Loss and delay-update probability. | Excitation width/position. | Starts a pluck articulation. |
| 32 | BELL | `BELL` | Eleven inharmonic partials with individual decay. | Partial decay/damping. | Alternating partial pitch offsets. | Strikes/restarts the partial envelopes. |
| 33 | DRUM | `DRUM` | Six tuned partials with filtered-noise interaction. | Modal decay behavior. | Cutoff, harmonic gain and high-range noise contribution. | Strikes/restarts the drum articulation. |

## Wavetable

| ID | Algorithm name | Display label | Synthesis and character | TIMBRE | COLOR | TRIG |
|---:|---|---|---|---|---|---|
| 40 | WTx4 | `WTx4` | Four-voice paraphonic wavetable chords and evolving textures. | Interpolated wavetable selection. | Interpolated chord selection. | Wavetable oscillator sync. |

## BRAIDFORGE engines

| ID | Algorithm name | Display label | Synthesis and character | TIMBRE | COLOR | TRIG |
|---:|---|---|---|---|---|---|
| 48 | INHR | `INHR` | Five-partial voice moving from harmonic tones to metallic, dissonant resonances. | Moves partial ratios toward inharmonic relationships. | Partial balance, decay and envelope sustain floor. | Starts/restarts the articulation. |
| 49 | FMBS | `FMBS` | Four-operator FM bass and percussion with amplitude, modulation and click envelopes. | FM depth and ratio structure. | Envelope rates and sustain target. | Starts/restarts the articulation. |
| 50 | 2XM | `2XM` | Dual band-limited oscillators, PWM/detune, SEM-style filtering, drive and folding. | PWM/detune, then drive and folding toward the upper range. | Filter response and output character. | No shape-specific TRIG action. |
| 51 | KSTR | `KSTR` | Three integer string voices with filtered-noise excitation, dispersion and two resonators. | Excitation brightness/dispersion and upper-range fold. | String decay/damping, body and resonator balance. | TRIG starts or restarts string excitation. |
| 57 | EBSM | `EBSM` | Three-root, pitch-tracked sample bass with resonant and nonlinear processing. | Resonance, then acidic and metallic emphasis. | Saturation, overdrive and folding. | Selects/restarts a sample articulation; pitch remains continuous during playback. |
| 59 | BASM | `BASM` | Six-operator percussion with additive/metallic structures, noise and pitch-envelope behavior. | Operator weighting/ratios, noise and pitch-envelope regions. | Decay and related noise/pitch rates, drive and wet amount. | Starts/restarts the percussion articulation; no indefinite gate sustain. |
| 60 | CURS | `CURS` | Spectral oscillator with Walsh, Fourier and Daubechies modes. | Spectral center, width and structure. | Folding and transition toward digital Edge. | Requests phase synchronization. |

### Patching the new engines

- **INHR:** send a slow envelope or stepped CV to TIMBRE for harmonic-to-metallic movement; sequence COLOR to vary the partial balance.
- **FMBS:** use pitch sequences and triggers for bass notes or hits; sweep TIMBRE for changing ratios and modulation depth.
- **2XM:** start with a detuned bass voice, then move TIMBRE into drive/fold and use COLOR for filter sweeps.
- **KSTR:** sequence pitch and excite the strings; modulate brightness and damping for plucks that open into resonant textures.
- **EBSM:** use triggers for new sample articulations, pitch CV for bass lines, and accent CV into COLOR for nonlinear weight.
- **BASM:** trigger individual hits and vary COLOR for decay and drive; move TIMBRE from low, weighty operators toward metallic structures.
- **CURS:** explore WLSH, FOUR and DAUB as separate spectral colours; use irregular TRIG pulses for phase-sync patterns. The chosen mode is not stored in snapshots.

For encoder navigation and snapshot behavior, see [USER_GUIDE.md](USER_GUIDE.md). The display strings are defined in `braids/settings.cc`; the algorithm dispatch is in `braids/macro_oscillator.cc` and `braids/digital_oscillator.cc`.
