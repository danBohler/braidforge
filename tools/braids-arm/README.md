# Braids ARM build audit

This directory builds the original Braids C/C++ sources and its audio bootloader
for the STM32F103xB (medium-density, 128 KiB flash, 20 KiB SRAM). It only
requests ELF and BIN analysis artifacts. It does not invoke `upload`, `wav`,
`hex`, or any hardware interface.

## Toolchain

- Base: Ubuntu 18.04, pinned by digest in `Dockerfile`.
- Arm GNU Embedded (Arduino build) GCC 4.8.3 20140228, revision 208322.
- Toolchain archive: `gcc-arm-none-eabi-4.8.3-2014q1-linux64.tar.gz` from
  `https://downloads.arduino.cc/`; SHA-256
  `d23f6626148396d6ec42a5b4d928955a703e0757829195fa71a939e5b86eecf6`.
- GNU Make 4.1 and Python 2.7.17 in the tested container.

The `braids/makefile` expects `/usr/local/arm-4.8.3/`. The helper explicitly
sets `TOOLCHAIN_PATH=/opt/arm-4.8.3/` for both targets. An initial attempt
without this override failed with `arm-none-eabi-g++: Command not found`;
no source or linker change was required.

Measured source revisions: eurorack `f4cfa7697095a28d292bff758beb51deb49b5a86`,
stmlib `e3bd7c9cc00e4364166f9905c0509b6ffd0535ec`, and
stm_audio_bootloader `1ec7d6374e2d305cb710170eb80de9b66e795792`.

## Reproduce

From the repository root on an x86_64 Docker host:

```sh
docker build -t braids-arm-audit:4.8.3 -f tools/braids-arm/Dockerfile tools/braids-arm
docker run --rm --network none --user "$(id -u):$(id -g)" \
  -v "$PWD:/src" braids-arm-audit:4.8.3 sh tools/braids-arm/build.sh
```

`build.sh` invokes the original makefiles with direct targets. Generated
application artifacts are `build/braids/braids.elf`, `.bin`, and `.map`;
the bootloader has its own `.elf` and `.map` in `build/braids_bootloader/`.
The makefiles also create objects and dependency files in ignored `build/`.
The application linker now limits FLASH to `0x08004000–0x0801EFFF` and asserts
that the flash initialization image of `.data` ends at or before `0x0801F000`.
The application makefile relinks when this script changes. After the BIN is
made, `build.sh` rejects any image larger than 110,592 bytes (108 KiB).
The measured `braids.bin` SHA-256 is
`2293ddb6d8e18fadf3daf5770b27912bb7ce9afbcb7d360d1e61ce032651e8a3`.

Inspect the ELF files with the toolchain in the container:

```sh
docker run --rm --network none -v "$PWD:/src:ro" braids-arm-audit:4.8.3 \
  /opt/arm-4.8.3/bin/arm-none-eabi-size \
  build/braids/braids.elf build/braids_bootloader/braids_bootloader.elf
docker run --rm --network none -v "$PWD:/src:ro" braids-arm-audit:4.8.3 \
  /opt/arm-4.8.3/bin/arm-none-eabi-readelf -W -l build/braids/braids.elf
docker run --rm --network none -v "$PWD:/src:ro" braids-arm-audit:4.8.3 \
  /opt/arm-4.8.3/bin/arm-none-eabi-readelf -W -S build/braids/braids.elf
```

The linker folds `.rodata` input sections into output `.text`. To reproduce
the split below, inspect `build/braids/braids.map`: the output `.text` starts
at `0x08004000`; input `.rodata*` starts at `0x0800D098`, and ends at
`0x0801C404`; `.init`/`.fini` occupy the last 24 bytes to `0x0801C41C`.

## Measured results (GCC 4.8.3)

| Item | Application | Bootloader |
| --- | ---: | ---: |
| Code and vector table within `.text` | 37,016 B | 5,888 B |
| `.rodata` within `.text` (includes alignment) | 62,316 B | 1,740 B |
| `.init` and `.fini` | 24 B | 24 B |
| Output `.text` total | 99,356 B | 7,652 B |
| `.data` in SRAM, loaded from flash | 816 B | 528 B |
| `.bss`, including reserved stack | 19,492 B | 5,228 B |
| Reserved stack within `.bss` | 512 B | 512 B |
| Flash load image (`.text + .data`) | **100,172 B** | **8,180 B** |
| SRAM allocated (`.data + .bss`) | **20,308 B** | **5,756 B** |

Application sections: `.text` at `0x08004000–0x0801C41B`;
`.data` VMA `0x20000000–0x2000032F`, flash LMA
`0x0801C41C–0x0801C74B`; `.bss` at
`0x20000330–0x20004F53`. The stack reservation is
`0x20000330–0x2000052F`. The BIN is exactly 100,172 bytes.

The application load image ends at **`0x0801C74C` exclusive**. Storage starts
at `0x0801F000`, leaving **10,420 bytes** before the four settings pages.
The linker and Docker build check now enforce a 110,592-byte (108 KiB) ceiling
including `.data` load bytes. This build has the same section sizes, section
addresses, BIN size, and BIN SHA-256 as the preceding audit. A test link with
a temporary 99,840-byte FLASH limit (large enough for `.text`, too small for
`.text + .data`) failed with `Braids application image overlaps settings flash`.

The bootloader load image ends at `0x08001FF4` exclusive, leaving 8,204
bytes before the application start at `0x08004000`. Its linker currently
allows 128 KiB, so the 16 KiB bootloader boundary is also a convention rather
than an enforced linker limit.

SRAM ends at `0x20005000`: only **172 bytes** lie above the application
`.bss`. This is static headroom, not extra stack. Startup initializes SP to
`_estack = 0x20000530`, so stack growth is limited by the 512-byte reservation
between `.data` and the remaining `.bss`.

## Risks and next step

- The linker protects the current `.text` and `.data` layout. Any future new
  loadable section needs review; the Docker BIN-size check catches total image
  growth, including such sections.
- SRAM is nearly full. A 16-preset array in RAM does not fit the measured
  static headroom; any added RAM must be budgeted against existing objects.
- `arm-none-eabi-size` alone hides the `.rodata` split because of the linker
  layout. Debug sections make the ELF file much larger than its flash image.
- The bootloader does not bound audio updates to the application region.
  The QPSK encoder accepts a BIN and pads to whole pages without checking the
  108 KiB limit. The source build path now checks size, but a separately
  supplied BIN can bypass it. The default JTAG upload recipe performs a mass
  erase. Neither path was run.

For the next microtask, design a flash-resident preset representation and a
RAM budget that fits within the measured headroom. Preserve a verified
calibration backup before any later storage migration.
