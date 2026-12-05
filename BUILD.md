# Reproducible Build

## Reference environment

- ARM GNU toolchain: Arduino GCC ARM Embedded **4.8.3-2014q1**, `-O2` for the inherited application by default.
- Target: Cortex-M3 / Thumb, STM32F10x medium density, 72 MHz.
- `stmlib` submodule commit: `9b75e3eca2509552d699236e38a45f2eb97e3c2e`.
- Application linker script: `stmlib/linker_scripts/stm32f10x_flash_md_application.ld`.
- C++ options include `-fno-exceptions -fno-rtti`; see `braids/makefile` and `stmlib/makefile.inc` for inherited flags.
- `tools/braids-arm/braidforge.mk` adds `-Os` only to the reviewed UI/settings/snapshot/storage translation units and the CURS engine. Other DSP sources remain at the inherited `-O2` setting. CURS is built with `CURSUS_MODES=3`.

The exact source snapshot and its per-file overrides are identified in [the 1.0 manifest](BRAIDFORGE_1_0_MANIFEST.json). Do not combine this recipe with the older Recovery build script.

## v1.0.1 candidate

Use `tools/braids-arm/build_braidforge_1_0_1.sh` from develop with the same environment variables and an empty external output directory. It uses the unchanged toolchain, linker and optimisation policy. The candidate produces 108,120 bytes, SHA-256 `d39844afbfd4213d3dab8b12f6b5a9b9ab33c06295c93274019035f4e306e1e3`, with 1,448 bytes before page 123 and 548 bytes unassigned SRAM. ABI passes. See [the candidate manifest](BRAIDFORGE_1_0_1_MANIFEST.json). Physical validation is pending. No firmware contains a personal preset bank.

## Reproduce the historical v1.0.0 tag

The commands below apply to the unchanged `v1.0.0` source tag, not the current v1.0.1 working tree.

Initialize the `stmlib` submodule at the manifest commit. Set `TOOLCHAIN_PATH` to the root containing `bin/arm-none-eabi-g++`, `arm-none-eabi-objcopy`, `arm-none-eabi-size` and `arm-none-eabi-readelf`. Pick a new, empty output directory outside the checkout:

```sh
export TOOLCHAIN_PATH=/path/to/arm-4.8.3
export BRAIDFORGE_OUTPUT_DIR=/path/outside/checkout/braidforge-1.0-build
mkdir -p "$BRAIDFORGE_OUTPUT_DIR"
test -z "$(find "$BRAIDFORGE_OUTPUT_DIR" -mindepth 1 -maxdepth 1 -print -quit)"
tools/braids-arm/build_braidforge_1_0.sh
```

The script performs a clean build, links the application, converts ELF to a raw BIN, runs the EBSM ABI verifier and checks exact size and SHA-256. It writes the BIN, ELF and MAP to the requested output directory. It does not invoke an upload target, access ST-LINK or touch hardware.

Expected results:

- BIN: 108,000 bytes; SHA-256 `0ea16c25760565c2098b34e2e1199df505b271dface8cc3e38f21b0f11d84c54`.
- ELF ABI check: `EbmbSampleEngine` size 88 bytes and the adjacent `ebsm_`/`shape_` members remain contiguous; PASS.
- The ELF and MAP file hashes can vary when absolute build/output paths differ because debug information and map paths are embedded. The executable BIN must still match exactly.

## Resources and memory check

The Braids generated tables/data in `braids/resources.*` are source inputs and stay in the repository. Do not regenerate them casually or replace them with a different resource set. The reference link reports 107,992 bytes text and 8 bytes data in the ELF, 19,924 bytes BSS, and produces a 108,000-byte application BIN. The installation boundary leaves 1,568 bytes before protected page 123; linker free space and linker region length are not interchangeable. Static RAM has 548 bytes unassigned by the reference link (20 KiB total minus `.data` and `.bss`); this is not a measured runtime stack or CPU guarantee.

## Validation and artifact handling

Check output hashes against the manifest and preserve release artifacts outside the source checkout. Run `python3 tools/braids-arm/verify_abi.py --readelf "$TOOLCHAIN_PATH/bin/arm-none-eabi-readelf" "$BRAIDFORGE_OUTPUT_DIR/braidforge-1.0.0.elf"` independently if needed. Keep BIN/ELF/MAP, full-flash reads, device-specific logs and local installer scripts out of the public tree. Never interpret a successful link as physical real-time validation.
