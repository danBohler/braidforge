# BRAIDFORGE

![BRAIDFORGE — alternative oscillator firmware by Dan Böhler](assets/braidforge-banner.png)

**Alternative oscillator firmware for the Braids format. Made for weight, motion and a little controlled damage.**

I’m **Dan Böhler**, and BRAIDFORGE grew out of time spent making music with one of my favourite Eurorack oscillators. I developed it for a friend’s **Codex Modulex UBraids**. My music is rooted mainly in techno and hard techno, especially the industrial side, with room for experimentation. I wanted this small, direct instrument to reach further into the bass, percussion and strange metallic sounds I use. Its range can also work well across other styles.

## Why BRAIDFORGE

Braids already has a deep library of sounds. BRAIDFORGE keeps the voices I reach for and makes room for a different set of tools: weightier basses, plucked strings, inharmonic tones, sample-based lines and spectral motion. Some original shapes made way for new voices. Shape IDs were kept stable, and the selector shows only voices that are available.

The idea is to make an oscillator that feels at home in a working rack: quick to patch, immediate to play and open to happy accidents. TIMBRE and COLOR are musical macros, so their roles change with the selected voice. Turn them, patch CV, send a trigger and listen for the useful edge.

## At a glance

- 31 selectable synthesis shapes, including seven BRAIDFORGE engines.
- Updated ZDRV ring modulation, with its original resonant voice at minimum COLOR.
- 64 snapshot slots, labelled `EM01`–`EM64` when empty and `PR01`–`PR64` when saved.
- `RONE` randomises the current shape; `RALL` also chooses another available shape.
- TIMBRE, COLOR, V/OCT, FM and TRIG patching, with per-shape behaviour.
- Firmware updates by audio WAV on the verified compatible setup; no STM32 programmer is needed for that normal update route.

## New engines and a changed voice

- **INHR** — five partials move from harmonic into inharmonic, bell-like territory.
- **FMBS** — four-operator FM for bass, punchy hits and bright percussion.
- **2XM** — two oscillators, PWM and detuning through a SEM-style filter, drive and folding.
- **KSTR** — Karplus–Strong-based strings with filtered-noise excitation, dispersion and resonators.
- **EBSM** — a three-root sampled bass voice for weighty lines, from clean fundamentals to resonant, driven tones.
- **BASM** — six-operator percussion, from tuned low hits to noisy snares and metal. It adapts Basimilus-style synthesis for this platform.
- **CURS** — Walsh, Fourier and Daubechies spectral modes, drawing on Cursus-style synthesis.
- **ZDRV** — the resonant phase-distortion voice gains a COLOR-controlled ring-modulated edge; minimum COLOR preserves its base sound.

## The 31 selectable shapes

The selector contains the 31 entries below. Classic Braids display glyphs are described in [SHAPES.md](SHAPES.md); the catalogue there also explains each voice’s TIMBRE, COLOR and TRIG behaviour.

| ID | Shape | Character |
|---:|---|---|
| 0 | CSAW | Bright saw with a pulse-derived edge |
| 1 | MORPH | Morphing waveforms, filtering and overdrive |
| 2 | SAW_SQUARE | Saw-to-square movement |
| 3 | FOLD | Sine/triangle wavefolding |
| 5 | SQUARE_SUB | Pulse with a lower square sub |
| 6 | SAW_SUB | Variable saw with a sub voice |
| 7 | SQUARE_SYNC | Hard-synced square tones |
| 8 | SAW_SYNC | Hard-synced saw tones |
| 9 | TRIPLE_SAW | Three intervalled saws |
| 10 | TRIPLE_SQUARE | Three intervalled square voices |
| 11 | TRIPLE_TRIANGLE | Softer three-voice intervals |
| 12 | TRIPLE_SINE | Clear three-tone combinations |
| 13 | TRIPLE_RING_MOD | Three sine phases and clangorous ring modulation |
| 14 | SAW_SWARM | Dense, detuned saws |
| 15 | SAW_COMB | Saw through a resonant comb character |
| 18 | ZDRV | Resonant phase distortion and ring modulation |
| 24 | HARM | Moving twelve-partial spectrum |
| 25 | FM | Sine phase modulation |
| 26 | FBFM | Feedback phase modulation |
| 27 | WTFM | Chaotic feedback FM |
| 28 | PLUK | Stochastic delay-line pluck |
| 32 | BELL | Inharmonic partials with individual decay |
| 33 | DRUM | Tuned partials and filtered-noise percussion |
| 40 | WTx4 | Four-voice paraphonic wavetable chords |
| 48 | INHR | Harmonic-to-inharmonic partials |
| 49 | FMBS | FM bass and percussion |
| 50 | 2XM | Dual-oscillator SEM-style voice |
| 51 | KSTR | Plucked strings and resonators |
| 57 | EBSM | Three-root sampled bass |
| 59 | BASM | Six-operator percussion |
| 60 | CURS | Walsh, Fourier and Daubechies spectral oscillator |

## Quick Start

1. Patch a sequencer or keyboard’s pitch output to **V/OCT** and **AUDIO OUT** to your mixer.
2. Select `SHAP`, click the encoder, turn to a shape and click again to return. The shape changes as you turn.
3. Play a few notes. Turn TIMBRE and COLOR; try slow CV into either input once you find a useful region.
4. Use **TRIG** for a pluck, percussion articulation or phase sync where that shape supports it. TRIG is not a universal sustain gate.
5. Save a sound you want to keep: open `SAVE`, choose an `EM` or `PR` slot, then confirm `YES`.

For friendly, step-by-step instructions, continue to the [full user guide](USER_GUIDE.md).

## Encoder quick guide

![Encoder gestures: turn to browse, click to enter or select, hold for a context-specific action](docs/images/encoder-gestures.svg)

| Gesture | Typical use |
|---|---|
| Turn | Browse a page, shape, slot or setting; change a value in an editor. |
| Short click, under 800 ms | Enter a page, load/select, confirm or leave a value editor, depending on context. |
| Hold, 800 ms or longer | Context action: randomise in `SHAP`, leave the preset browser, cancel a save before writing, or open a special preference action. |

A hold is **not** a universal back button. The [navigation diagram](docs/images/menu-navigation.svg) and [full guide](USER_GUIDE.md#encoder-and-navigation) show where each gesture goes.

## Presets

![An empty preset is EM01; a stored preset is PR01](docs/images/preset-labels.svg)

There are 64 slots. `EM` means empty; `PR` means a saved preset. In `PRST`, turn to browse without changing the sound, then click a saved `PRnn` slot to load it immediately. Clicking an `EMnn` slot selects it and mutes the output until you choose a shape. To save, use `SAVE`, choose an empty or existing slot, then change `NO` to `YES` and click. Confirming over a `PRnn` replaces it.

![Preset workflow: browse and load, or choose a destination and confirm a save](docs/images/preset-workflow.svg)

Presets survive power cycles and are preserved by firmware updates. The firmware does not include personal presets. v1.0.1 makes slot labels clearer and the first save easier to follow; existing presets remain untouched during an update. See [Preset management](USER_GUIDE.md#presets-empty-slots-and-saved-sounds) for full examples, unsaved edits and storage messages.

## Update by audio

![Audio update connection: mono line output from the interface to the module FM input](docs/images/audio-connection.svg)

**Test the v1.0.1 candidate:** [download BRAIDFORGE-v1.0.1-audio-update.wav](downloads/BRAIDFORGE-v1.0.1-audio-update.wav) (8.4 MB, SHA-256 `55bba6c7598da8bd51cb8d1858b1da38b322cc002adf493889eef8509b637d06`). It has passed offline receiver validation but has **not** been physically tested. Use it for a test on the verified Codex Modulex UBraids and report the result before treating it as a stable release.

The [v1.0.0 updater](downloads/BRAIDFORGE-v1.0.0-audio-update.wav) (SHA-256 `5f7ee55a45bd10d5e1f9549ed9b0a37b1c5581fe95bc9159259b537d4e87de24`) is the physically tested fallback. These are audio data files to play into **FM**, not firmware BINs.

The v1.0.0 audio update was tested on a **Codex Modulex UBraids**. It is not confirmed to work on every Braids-format module. The BRAIDFORGE image already contains the selected 31-shape catalogue, with retired shapes omitted to fit; users do not need to remove shapes themselves. Before updating another unit, check its bootloader and hardware compatibility. Use a clean 48 kHz mono playback path, set FINE to noon and the FM attenuverter fully positive, power on while holding the encoder, wait for `RDY`, then play the complete file once from the beginning. Do not process, resample, normalise or interrupt the WAV.

![The updater waits at RDY, then its received-page count advances](docs/images/audio-update-display.svg)

The v1.0.0 update was physically successful on the development module. The v1.0.1 candidate has passed offline receiver validation; it has **not** yet been physically tested. Read the complete [audio update and recovery instructions](INSTALLATION.md) before updating. Other compatible-looking clones are not automatically verified.

## Compatibility

The approved v1.0 reference was played on a µBraids/UBraids using an STM32F103CBT6. The v1.0.0 audio update also succeeded on the Codex Modulex UBraids used during development. Board wiring, bootloader and protected storage matter, so those results do not certify every Braids-format module. Check [hardware compatibility](HARDWARE_COMPATIBILITY.md) first.

## Guides and project details

- [Complete user guide](USER_GUIDE.md)
- [All shapes and control mappings](SHAPES.md)
- [Installation and recovery](INSTALLATION.md)
- [Build notes](BUILD.md) · [Architecture](ARCHITECTURE.md) · [Known issues](KNOWN_ISSUES.md)
- [Changelog](CHANGELOG.md) · [Third-party notices](THIRD_PARTY_NOTICES.md)
- [v1.0.1 candidate manifest](BRAIDFORGE_1_0_1_MANIFEST.json)

## Credits

BRAIDFORGE is Dan Böhler’s independent project, built on Mutable Instruments’ Braids firmware and the work of the Eurorack community. Thanks to the friend who lent the Codex Modulex UBraids used during development. Engine inspirations and upstream licenses are described in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). BRAIDFORGE is not an official Mutable Instruments or Codex Modulex product.
