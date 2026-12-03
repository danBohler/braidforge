# Third-Party Notices and Provenance

This file records the notices and provenance found in the repository and supplied project records. It is not a legal opinion or a grant of rights.

## Mutable Instruments Braids and stmlib

BRAIDFORGE is based on the Mutable Instruments Braids firmware and uses `stmlib`. The upstream MIT notices are retained in source files and `stmlib/LICENSE`; retain them in source distributions and derived copies. BRAIDFORGE is not an official Mutable Instruments product. The STM32 peripheral library has its own notice in the corresponding vendored dependency; preserve that notice with the dependency.

## EBSM sample material

The repository retains `tools/braids-arm/prototypes/SYNTH_BASS_2_CC0_LICENSE.txt` and the older provenance record for FreePats Synth Bass #2, version 2021-04-05. That record identifies `samples/C2.wav` in the archive by SHA-256 `a591ead857d16595c102659fdc7f97bc6bbe053dfce07a6e95a67c68a44d8e3c`; it describes a Hexter software-synthesizer rendering of a DX7 “BASS 1” patch, not a hardware recording.

The final EBSM engine contains three 300 ms ADPCM roots (C2/C3/C4) plus seek/checkpoint data. Existing records do not map every final root back to an original file hash and conversion manifest. Therefore the C2 notice alone does not establish the provenance of every byte in the final root set. Preserve the existing CC0 notice and private derivation records; complete per-root provenance before claiming a complete asset chain.

## Iteritas-derived work

The supplied `ITERITAS_TO_BRAIDFORGE_HANDOFF` records a personal-use-only condition and does not provide a redistribution grant for the supplied derived implementation/resources. The relevant BRAIDFORGE work and source provenance must retain that condition in project handling. This repository is private; this notice does not assess or broaden the permitted use.

## Other algorithms and references

Several engines use established DSP techniques or are conceptually inspired by instrument architectures. Describe these as technical inspiration unless source manifests show code or assets were actually reused. Do not claim exact emulation, endorsement, or a code port without evidence. Keep source-level author notices intact wherever code was adapted.

## Dependency review

Check each dependency's own license file and retain it with that dependency. No third-party notice in this document replaces the license text shipped with the relevant source or asset.
