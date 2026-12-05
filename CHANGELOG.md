# Changelog

## BRAIDFORGE 1.0.1 — candidate, physical validation pending

- Empty preset slots now use `EM01`–`EM64`; saved presets keep `PR01`–`PR64`.
- Completely erased preset banks present 64 empty slots without writing at boot. The first explicit save initialises the existing bank format with one preset, leaving the other slots empty. Existing valid presets stay intact.
- Documented audio firmware updates after the user-reported successful v1.0.0 update on the Codex Modulex UBraids. The v1.0.1 WAV passes original-receiver offline decoding; physical testing is pending.
- DSP, wave resources, shape IDs, macro controls, randomisation, preferences and calibration are unchanged.

## BRAIDFORGE 1.0.0 — approved baseline

- Consolidated the user-approved 108,000-byte application image and reproducible ARM build recipe.
- Added seven selectable BRAIDFORGE engines at stable IDs: INHR (48), FMBS (49), 2XM (50), KSTR (51), EBSM (57), BASM (59) and CURS (60).
- Added the approved COLOR-controlled ring-modulation route to ZDRV (18); TIMBRE retains its resonant phase-distortion sweep.
- Restored BASM to the approved six-operator implementation: minimum nominal decay 275 ms, without the experimental continuous-gate sustain path.
- Added the shared CURS engine with Walsh, Fourier and Daubechies modes.
- Kept the approved original Braids shape families and WTx4; retired underused and experimental voices without renumbering their reserved IDs. The current playable catalogue is in [SHAPES.md](SHAPES.md).
- Added the `PRST` / `SHAP` / `SAVE` / `PREF` carousel, `PR01`–`PR64` snapshot labels and `RONE` / `RALL` randomization display.
- Added persistent 64-slot snapshots with a versioned record format. Global preference writes remain unavailable in this build.

This is a product-level summary, not a chronological debug log. Earlier development reports and discarded variants remain in the private project archive, not in this changelog.
