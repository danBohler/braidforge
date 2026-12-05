# Architecture

## Runtime

BRAIDFORGE retains the Braids application structure: the audio engine renders 24-sample blocks at a nominal 96 kHz, the oscillator dispatcher selects a stable shape ID, and the UI maps encoder, pitch, trigger and macro-control input into each engine. The tested target is a 72 MHz STM32F103 with no hardware FPU. The firmware is single-voice at the application level; voice and resonator counts below are internal to individual engines.

## Oscillator engines

Original analog and digital renderers continue through `MacroOscillator` and `DigitalOscillator`. BRAIDFORGE-specific engines are dispatched by the existing shape tables:

- **INHR (48):** inharmonic partial synthesis.
- **FMBS (49):** fixed-point FM voice tuned for bass and percussion.
- **2XM (50):** two-oscillator SEM-inspired voice with PWM/detune, a state-variable filter and the approved drive/fold path.
- **KSTR (51):** three integer string voices with shared excitation and two resonators.
- **EBSM (57):** three-root, pitch-tracked sample voice with resonant and nonlinear color processing.
- **BASM (59):** six-operator additive/percussive synthesis with evolving harmonic structure, noise and bounded drive/folding.
- **CURS (60):** one spectral engine with Walsh, Fourier and Daubechies modes, dynamic 32-point spectral tables, folding and Edge behavior.
- **ZDRV (18):** existing digital-filter oscillator with the approved color-controlled ring-modulation treatment.

The exact ID, availability and macro mapping are maintained in [SHAPES.md](SHAPES.md). Shape-specific implementations are not interchangeable: TRIG may articulate an envelope or synchronize phase depending on the selected renderer.

## Audio and resources

The main audio path uses fixed-point arithmetic on the Cortex-M3. Selected engines use lower internal update rates and interpolation; the hardware output remains on the common 96 kHz path. EBSM source playback is at 24 kHz with effects updated at 48 kHz. BASM uses pitch-dependent tonal cadence. These are engine-local policies, not a change to the global audio scheduler.

The application reuses the established Braids storage arena and linker memory map. The reference link uses 8 bytes of initialized data and 19,924 bytes of BSS; the 20 KiB RAM total leaves 548 bytes not assigned by those sections. That figure is not a measured stack watermark. The 108,000-byte image leaves 1,568 bytes before protected page 123 in the validated install window. See [BUILD.md](BUILD.md) and [HARDWARE_COMPATIBILITY.md](HARDWARE_COMPATIBILITY.md).

## Controls and persistence

Common pitch and macro-control handling feeds per-engine TIMBRE and COLOR values; engines define their own mappings. UI snapshots hold shape, TIMBRE, COLOR and a short name in the existing version-1 record layout. Global preferences are read through the storage layer, but the normal global-settings save path is unavailable in this build. CURS mode selection is volatile and is not included in snapshot data.

The encoder UI is described in [USER_GUIDE.md](USER_GUIDE.md). Keep storage layouts and stable shape IDs unchanged unless a separately reviewed migration is provided.

## Validation tools

- `tools/braids-arm/build_braidforge_1_0_1.sh` performs a clean ARM link, BIN extraction, ABI check and exact BIN hash gate.
- `tools/braids-arm/verify_abi.py` checks the EBSM class/member layout expected by the shared runtime.
- Historical model-specific validators and tests remain under `tools/braids-arm/prototypes/`; names containing `prototypes` do not imply that every file is disposable. Some headers and engines in that tree are linked by the product build.

The repository does not claim a formal worst-case execution-time proof. The user-approved hardware tests establish observed operation on the board documented in [HARDWARE_COMPATIBILITY.md](HARDWARE_COMPATIBILITY.md).
