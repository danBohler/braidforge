# EBSM audio provenance

EBSM uses a 512-byte two-cycle wavetable and a 1,152-byte PCM8 attack derived
from FreePats **Synth Bass #2**, version 2021-04-05. The source is a recording
of the Hexter software synthesizer simulating the Yamaha DX7 "BASS 1" patch;
it is not a recording of DX7 hardware.

- Project: https://freepats.zenvoid.org/Synthesizer/synth-bass.html
- Repository: https://github.com/freepats/synth-bass-2
- Repository commit: `66e5cee74977d2b7804ce9820c1667e7aaf3737f`
- Release archive: `SynthBass2-SFZ+WAV-20210405.7z`, SHA-256
  `5b863b5a49452401fe1511d9166cff61f113b363d84d5a14363d5295481d781a`
- Selected source: `samples/C2.wav` inside that archive, SHA-256
  `a591ead857d16595c102659fdc7f97bc6bbe053dfce07a6e95a67c68a44d8e3c`
- License: Creative Commons CC0 1.0. The source license text is retained in
  `SYNTH_BASS_2_CC0_LICENSE.txt` alongside this file.

The original source files, hashes, conversion metadata, and comparative WAVs
are archived offline in
`/home/bohler/backups/braidforge-ebmb-real-20261106/`. No original audio is
modified in that archive. `ebmb_sample_data.h` contains only the compact
derived PCM8 arrays used by the experimental firmware candidate.
