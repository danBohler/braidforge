# Hardware Compatibility

## Verified configuration

The BRAIDFORGE 1.0 reference image has been installed and auditioned on a **µBraids using an STM32F103CBT6**, STM32 device ID `0x0410`, running at 72 MHz with 128 KiB flash and 20 KiB SRAM. Audio runs at 96 kHz in 24-sample blocks. The approved BIN is 108,000 bytes with SHA-256 `0ea16c25760565c2098b34e2e1199df505b271dface8cc3e38f21b0f11d84c54`.

The user reported the approved motors operating correctly after the final ZDRV/BASM consolidation. This is an observed test on that unit; it is not a compatibility certification for every µBraids revision.

The v1.0.0 QPSK audio update through FM was successful on the Codex Modulex UBraids used during development. The public [v1.0.0 updater WAV](downloads/BRAIDFORGE-v1.0.0-audio-update.wav) is the same tested file. The v1.0.1 candidate is compiled and validated offline only; it has not yet been installed or approved on hardware.

BRAIDFORGE's distributed firmware already contains the 31-shape catalogue listed in [SHAPES.md](SHAPES.md). Retired shapes were omitted when the firmware was built to fit its application flash region; users do not have to remove shapes manually. This does not make the image universally compatible: the bootloader, flash layout and board design must also match.

## Not verified

- Original Mutable Instruments Braids hardware variants.
- Other microcontroller substitutions or clock configurations.
- Third-party clones with different display, encoder, analog front end, calibration or flash layout.
- Formal worst-case audio timing over all voltage, temperature and component tolerances.

Do not infer compatibility from the STM32 part number alone. Board wiring, bootloader and protected storage layout also matter. Confirm the exact board and use its own verified backup before installing any image.

## Memory and real-time limits

The v1.0.1 candidate is 108,120 bytes and leaves 1,448 bytes before page 123. Its `.data`/`.bss` and unassigned SRAM remain unchanged at 8 / 19,924 / 548 bytes.


On the reference link, the 108,000-byte application leaves 1,568 bytes in the validated application erase window before protected page 123. The ELF reports `.data` 8 bytes and `.bss` 19,924 bytes, leaving 548 bytes of the 20 KiB SRAM unassigned. Unassigned SRAM is not equivalent to measured stack headroom. The application has passed user-directed musical use, but no formal WCET proof is claimed.
