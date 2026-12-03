# Changelog

## BRAIDFORGE 1.0.0 — approved baseline

- Consolidated the user-approved 108,000-byte application image and reproducible ARM build recipe.
- Added seven selectable BRAIDFORGE engines at stable IDs: INHR (48), FMBS (49), 2XM (50), KSTR (51), EBSM (57), BASM (59) and CURS (60).
- Added the approved COLOR-controlled ring-modulation route to ZDRV (18); TIMBRE retains its resonant phase-distortion sweep.
- Restored BASM to the approved six-operator implementation: minimum nominal decay 275 ms, without the experimental continuous-gate sustain path.
- Added the shared CURS engine with Walsh, Fourier and Daubechies modes.
- Kept the approved original Braids shape families and WTx4 (40); withdrew BUZZ (4), BOWD (29), BLOW (30), KICK (34), CYMB (35), EBSL (52) and EBIN (54) without renumbering IDs.
- Added the `PRST` / `SHAP` / `SAVE` / `PREF` carousel, `PR01`–`PR64` snapshot labels and `RONE` / `RALL` randomization display.
- Added persistent 64-slot snapshots with a versioned record format. Global preference writes remain unavailable in this build.

This is a product-level summary, not a chronological debug log. Earlier development reports and discarded variants remain in the private project archive, not in this changelog.
