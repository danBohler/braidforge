# BRAIDFORGE

A different direction for one of my favourite Eurorack oscillators.

![BRAIDFORGE — alternative oscillator firmware by Dan Böhler](assets/braidforge-banner.png)

BRAIDFORGE is my personal firmware for the Braids platform. I’m Dan Böhler, and I built it around the sounds I reach for in industrial techno, EBM, coldwave, synthwave, noise and experimental music.

Braids has long been one of my favourite oscillators. I developed this firmware using a friend’s **UBraids**, a Braids-compatible module made by Codex Modulex. I wanted to bring in the kinds of synthesis and musical functions I had always wished this module could offer.

I retired a handful of shapes I used less often to make room for voices that felt more useful to me. The aim was never to collect algorithms for their own sake. I wanted an instrument with weight, character and enough range to make sense in the studio and on stage.

## What’s in the rack

- 31 selectable shapes, keeping their established shape slots.
- Seven new synthesis engines, alongside selected changes to existing Braids voices.
- 64 snapshot presets, partial and full randomisation, and per-shape TIMBRE/COLOR mappings.
- V/OCT, CV and TRIG connections for expressive patching.
- An interface built around the four-character display and encoder.

## New engines

### INHR — Inharmonic voice

Five partials move from harmonic relationships into metallic, dissonant and bell-like territory. Try slow TIMBRE CV for a changing spectrum, or sequence COLOR for evolving partial balance.

### FMBS — FM bass and percussion

A four-operator FM voice with dedicated amplitude, modulation and click envelopes. It moves comfortably between bass notes, punchy hits and bright metallic percussion.

### 2XM — Dual-oscillator voice

Two band-limited oscillators, PWM and detuning feed a SEM-style filter, with drive and folding toward the more aggressive end of TIMBRE. It is a good starting point for raw basslines and rough-edged leads.

### KSTR — Digital strings

Three Karplus–Strong-based string voices combine filtered-noise excitation, dispersion and two resonators. Try short triggers for plucks, or push the macros toward wire-like and metallic textures.

### EBSM — Sample-based bass

Three pitch-tracked sample roots give EBSM its bass foundation. TIMBRE moves through resonant, acidic and metallic colours; COLOR adds saturation, overdrive and folding. It suits synthwave, coldwave, EBM and industrial lines.

### BASM — Six-operator percussion

Six operators build weighty hits, tuned percussion, noisy snares and metallic sounds. TIMBRE reshapes the operator structure; COLOR moves the decay and nonlinear character. This is BRAIDFORGE’s own adaptation of Basimilus Iteritas synthesis ideas, not a claim of exact reproduction.

### CURS — Spectral oscillator

One engine offers Walsh, Fourier and Daubechies spectral modes, with moving spectral shapes, folding and a digital Edge range. Its synthesis draws on Cursus Iteritas as a reference, without claiming an exact copy.

## A familiar voice with a new colour

### ZDRV — Ring-modulated resonant voice

ZDRV keeps its resonant phase-distortion voice and adds a progressively stronger ring-modulated colour. At minimum COLOR the original voice remains; turn it up for sharper, more metallic motion.

## The 31 selectable shapes

The names below identify the selectable algorithms. Some classic Braids shapes use waveform glyphs on the module display instead of spelling out the descriptive name; [SHAPES.md](SHAPES.md) records both.

| Family | Shape | A place to start |
| --- | --- | --- |
| Classic waveforms | CSAW | A bright saw with an extra pulse-derived edge. |
| Classic waveforms | MORPH | Move between familiar waveform colours, then add filtering and overdrive. |
| Classic waveforms | SAW_SQUARE | Sweep from a shaped saw toward a square wave. |
| Classic waveforms | FOLD | Bring a sine/triangle voice into folded harmonics. |
| Sub and sync | SQUARE_SUB | Add a lower square tone under the main pulse. |
| Sub and sync | SAW_SUB | Thicken a variable saw with a sub voice. |
| Sub and sync | SQUARE_SYNC | Hard-sync square tones for sharp, animated edges. |
| Sub and sync | SAW_SYNC | Hard-sync saws for moving, cutting harmonics. |
| Multi-oscillator | TRIPLE_SAW | Three saws for broad intervals and dense chords. |
| Multi-oscillator | TRIPLE_SQUARE | Three square voices with interval movement. |
| Multi-oscillator | TRIPLE_TRIANGLE | A softer three-voice interval sound. |
| Multi-oscillator | TRIPLE_SINE | Clean three-tone combinations. |
| Multi-oscillator | TRIPLE_RING_MOD | Three sine phases for clangorous ring-mod tones. |
| Multi-oscillator | SAW_SWARM | Detuned saw density with high-pass shaping. |
| Multi-oscillator | SAW_COMB | Saw harmonics through a resonant comb character. |
| Resonant and FM | ZDRV | Resonant phase distortion with COLOR-controlled ring modulation. |
| Resonant and FM | HARM | A moving twelve-partial spectrum. |
| Resonant and FM | FM | Direct, expressive sine phase modulation. |
| Resonant and FM | FBFM | Feedback phase modulation with a more unstable edge. |
| Resonant and FM | WTFM | Chaotic feedback FM for unruly, shifting tones. |
| Physical and percussion | PLUK | A stochastic delay-line pluck with controllable loss and excitation. |
| Physical and percussion | BELL | Inharmonic partials with individual decay. |
| Physical and percussion | DRUM | Tuned partials meet filtered-noise percussion. |
| Wavetable | WTx4 | Four-voice paraphonic wavetable chords and textures. |
| BRAIDFORGE engines | INHR | Harmonic tones open into metallic, dissonant partials. |
| BRAIDFORGE engines | FMBS | FM bass, sharp percussion and bright metallic hits. |
| BRAIDFORGE engines | 2XM | Filtered dual oscillators grow from bass into drive and fold. |
| BRAIDFORGE engines | KSTR | Plucked strings, resonators and metallic wire-like sounds. |
| BRAIDFORGE engines | EBSM | A sampled bass voice shaped by resonant and nonlinear colour. |
| BRAIDFORGE engines | BASM | From weighty tuned hits to noisy metallic percussion. |
| BRAIDFORGE engines | CURS | Spectral motion from smooth shapes to digital edges. |

For all 31 shapes, including their TIMBRE, COLOR and TRIG behaviour, see the [shape guide](SHAPES.md).

## A few patch ideas

Try slow TIMBRE CV on INHR, an accent envelope into EBSM COLOR, or stepped COLOR changes on BASM for different decay and drive. On CURS, switch among its spectral modes and clock phase sync from an irregular trigger pattern. KSTR responds well to pitch sequences and macro movement for plucks that turn into resonant textures.

## Presets, randomisation and controls

There are 64 snapshots, shown as `PR01`–`PR64`. `RONE` keeps the current shape and randomises its macros; `RALL` chooses a selectable shape as well. TIMBRE and COLOR have a different musical role in every engine, and TRIG may strike a sound or sync its phase. The [user guide](USER_GUIDE.md) covers the encoder, snapshots, CV, TRIG and preferences.

## Firmware and hardware

BRAIDFORGE 1.0.0 is the user-approved baseline and has been installed and played on the UBraids used during development. Other Braids-compatible hardware has not been verified; check [hardware compatibility](HARDWARE_COMPATIBILITY.md) and the [installation notes](INSTALLATION.md) before considering an update.

An audio firmware update (`.wav`) is planned to make trying BRAIDFORGE easier on compatible modules. It is **not available yet**. The update procedure, hardware compatibility and redistribution permissions still need to be checked; no WAV installation method is claimed as validated.

## Build and more

- [Build the firmware](BUILD.md) · [Install and recover](INSTALLATION.md) · [Architecture](ARCHITECTURE.md)
- [User guide](USER_GUIDE.md) · [Shape guide](SHAPES.md) · [Known issues](KNOWN_ISSUES.md)
- [Changelog](CHANGELOG.md) · [Roadmap](ROADMAP.md) · [Contributing](CONTRIBUTING.md)
- [Third-party notices and provenance](THIRD_PARTY_NOTICES.md) · [BRAIDFORGE 1.0.0 manifest](BRAIDFORGE_1_0_MANIFEST.json)

## Credits

BRAIDFORGE is my project, built on Mutable Instruments’ Braids firmware and the work of the modular-synth community. I’m grateful to my friend for lending me the Codex Modulex UBraids used during development.

Credits, source history and known resource provenance are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). BRAIDFORGE is an independent project, not an official Mutable Instruments or Codex Modulex product.

## Media

- **Banner:** the BRAIDFORGE artwork shown above is stored at `assets/braidforge-banner.png`.
- **Module photographs:** space reserved for photos of the finished instrument.
- **Sound demos:** space reserved for recordings with documented provenance.
