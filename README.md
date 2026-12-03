# BRAIDFORGE 1.0

**An experimental firmware for the Braids and µBraids family, shaped for industrial rhythm, percussion and exploratory synthesis.**

BRAIDFORGE keeps the familiar Braids oscillator workflow and stable shape IDs while adding a small set of purpose-built digital voices and selected changes to existing algorithms. Its sound ranges from bass weight and tuned impact to inharmonic resonance, spectral motion, noise and aggressive waveshaping. The engines are described by their actual signal paths; names of commercial instruments are not claims of exact emulation or affiliation.

> This repository is a private project. See [Third-party notices](THIRD_PARTY_NOTICES.md) for source and sample provenance and the restrictions recorded with the supplied Iteritas reconstruction handoff.

## What is in 1.0

- 31 selectable shapes with stable IDs; unavailable IDs are not renumbered and are not silently redirected.
- New BRAIDFORGE voices: **INHR**, **FMBS**, **2XM**, **KSTR**, **EBSM**, **BASM** and **CURS**.
- Approved ZDRV ring-modulation treatment and a four-character interface for shape, preset and preference menus.
- 64 snapshot slots shown as `PR01`–`PR64`, plus `RONE` and `RALL` randomization.
- The inherited analog and digital Braids oscillator families that remain available in this build.

The firmware is built for a 96 kHz audio timer in 24-sample blocks on the tested STM32F103-based µBraids. The firmware image is 108,000 bytes. It is not a general-purpose firmware for every Braids-family board; see [hardware compatibility](HARDWARE_COMPATIBILITY.md).

## Sound and engines

BRAIDFORGE combines additive and FM voices, tuned digital strings, sample-based articulation, spectral table synthesis and resonant phase-distortion. The new engines are independent designs or adaptations of documented DSP ideas; BRAIDFORGE does not claim that they reproduce commercial instruments exactly. See the complete ID, availability and control catalogue in [SHAPES.md](SHAPES.md).

## Controls and workflow

The encoder opens the four-item carousel: `PRST`, `SHAP`, `SAVE`, `PREF`. Shape-specific TIMBRE and COLOR mappings are documented individually. The user guide covers encoder gestures, presets, CV, TRIG and the limits of preference persistence. The 64 snapshot slots store a shape, its two macro values and a short name; selecting a snapshot does not rewrite the global shape setting.

## Documentation

- [User guide](USER_GUIDE.md)
- [Shape catalogue](SHAPES.md)
- [Architecture](ARCHITECTURE.md)
- [Build from source](BUILD.md)
- [Installation and recovery](INSTALLATION.md)
- [Hardware compatibility](HARDWARE_COMPATIBILITY.md)
- [Known issues and limits](KNOWN_ISSUES.md)
- [Change log](CHANGELOG.md)
- [Roadmap](ROADMAP.md)
- [Contribution and maintenance rules](CONTRIBUTING.md)
- [Third-party notices](THIRD_PARTY_NOTICES.md)
- [1.0 build manifest](BRAIDFORGE_1_0_MANIFEST.json)

## Build and installation

Use the pinned ARM GCC 4.8.3 toolchain and the repository's clean, hash-checking script. The script writes its build products to an explicit directory outside the checkout and does not upload firmware. Follow [BUILD.md](BUILD.md) and [INSTALLATION.md](INSTALLATION.md); do not use the inherited revision-specific installers.

## Status

BRAIDFORGE 1.0 is the user-approved musical baseline and has been installed and auditioned on the hardware documented in [HARDWARE_COMPATIBILITY.md](HARDWARE_COMPATIBILITY.md). The build has been reproduced byte-for-byte from the consolidated source snapshot. No formal worst-case execution-time guarantee is claimed.

## Credits

BRAIDFORGE is based on the Mutable Instruments Braids firmware and stmlib. Their authorship notices and the ST peripheral-library notice remain with the source. Additional engine and audio-resource provenance is listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). BRAIDFORGE is an independent community project and is not presented as an official Mutable Instruments product.

## Media

- **Product photograph:** reserved for an approved image.
- **BRAIDFORGE logo:** reserved for approved artwork.
- **Sound demos:** reserved for recordings with documented source and permission.

No media assets or external demo links are included yet.
