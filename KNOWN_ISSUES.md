# Known Issues and Limits

## Confirmed

- **v1.0.1 candidate:** empty-slot and first-save behaviour pass host tests, and its audio update passes offline decoding. Physical installation/save testing remains pending. Audio updating v1.0.0 succeeded on the development Codex Modulex UBraids, not on every clone.
- **Preset cleanup:** there is no UI clear-all operation. Optional cleanup touches only preset pages 125/127 after a separate backup and authorisation; see [INSTALLATION.md](INSTALLATION.md).

- **Global preference persistence:** the global settings save path is unavailable in this build. Existing settings can be read; do not assume that changing a preference writes it permanently. Snapshot save is a separate UI/storage operation.
- **CURS mode persistence:** Walsh/Fourier/Daubechies mode is runtime state and is not stored in the snapshot record. Re-select the desired mode after restarting or loading a snapshot.
- **Shape-specific controls:** TIMBRE, COLOR, CV and TRIG do not have one universal meaning. Consult [SHAPES.md](SHAPES.md).
- **Internal IDs:** some original IDs remain reserved or unavailable. Legacy snapshots referring to unavailable IDs are not silently redirected to a different engine.
- **Real-time evidence:** physical listening and observed counters are not a formal worst-case execution-time or stack proof. The normal image does not expose a complete per-engine DWT profile.
- **EBSM sample provenance:** the older C2 source and CC0 notice are traceable, but the available repository records do not establish a per-root source hash and conversion chain for all three final ADPCM roots. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Technical risks, not confirmed failures

- The reference link leaves 548 bytes outside `.data` and `.bss`; actual peak stack use depends on call paths and interrupts and is not implied by that number.
- Only one STM32F103CBT6-based µBraids has been documented as tested. Other board variants need separate validation.
- Exact ELF and MAP hashes can vary with checkout/output paths even when the application BIN is identical because build paths may appear in debug/map data.

## Future work

Collect studio and live-use observations before proposing changes. Do not treat archived experiments or old diagnostic symptoms as current defects without reproducing them on the approved source.
