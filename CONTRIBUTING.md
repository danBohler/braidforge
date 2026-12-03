# Contributing and Maintenance

BRAIDFORGE 1.0 is a user-approved musical reference. Keep changes narrow and preserve unrelated engines.

## Change rules

1. Do not alter an approved engine, control mapping, UI behavior, storage format or stable shape ID without explicit scope for that change.
2. Keep unavailable IDs reserved. Never redirect a snapshot silently to another sound.
3. Keep operational code in its existing upstream-oriented directories. Review actual build dependencies before moving or removing anything under `tools/braids-arm/prototypes/`.
4. Do not include device-specific full-flash reads, Option Bytes, extracted snapshots, credentials or local installer logs in source control.
5. Keep generated BIN/ELF/MAP and WAV comparisons in private artifact storage unless their inclusion is explicitly reviewed.

## Required checks for source changes

- Build from a clean output directory with the toolchain and flags in [BUILD.md](BUILD.md).
- Run `tools/braids-arm/verify_abi.py` for changes affecting EBSM layout or shared ABI.
- Add or run a targeted regression for each affected renderer and protected engines; do not rely on symbol presence alone.
- Compare output at equal gain when validating audio changes. Distinguish exact PCM checks from listening-based acceptance.
- Review ELF/MAP, flash boundary, SRAM and stack implications for changes to state, tables or call depth.
- Test physical timing on the target before claiming real-time margins. Desktop estimates are not hardware measurements.
- Use a verified device-specific backup and page-limited readback procedure for any separately authorized installation. Never mass erase or execute SAVE as part of validation.

## Review and release

Document behavior from the final source, not proposals or historical candidates. Record source and artifact hashes. Keep third-party notices adjacent to derived assets. Do not publish a release or redistribute restricted resources until provenance and applicable permissions have been reviewed.
