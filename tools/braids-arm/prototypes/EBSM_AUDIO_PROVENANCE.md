# EBSM audio provenance

The repository includes an older provenance record for FreePats **Synth Bass #2**, version 2021-04-05. It identifies `samples/C2.wav` from `SynthBass2-SFZ+WAV-20210405.7z` (archive SHA-256 `5b863b5a49452401fe1511d9166cff61f113b363d84d5a14363d5295481d781a`; selected C2 file SHA-256 `a591ead857d16595c102659fdc7f97bc6bbe053dfce07a6e95a67c68a44d8e3c`). The retained notice labels that source CC0 1.0 and describes it as a Hexter software-synthesizer rendering of the Yamaha DX7 “BASS 1” patch, not a recording of DX7 hardware. See `SYNTH_BASS_2_CC0_LICENSE.txt`.

The approved BRAIDFORGE 1.0 EBSM implementation is different from the earlier PCM8 attack/wavetable prototype: it uses three 300 ms ADPCM roots (C2/C3/C4) with seek/checkpoint data. The available repository records do not include a complete per-root source hash and conversion manifest tying every final root byte to the identified C2 file or other source files. Therefore the older C2 record must not be read as complete provenance for the final three-root dataset.

Detailed source audio, conversion records and comparisons are retained in private project backups. The public source tree keeps the compact derived data required by the build and the known CC0 notice. Complete per-root provenance is still an outstanding documentation item.
