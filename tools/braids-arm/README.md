# BRAIDFORGE ARM build tools

`build_braidforge_1_0_1.sh` builds the current v1.0.1 candidate. The original `build_braidforge_1_0.sh`, used at the `v1.0.0` source tag, builds the approved BRAIDFORGE 1.0 application with the pinned ARM GCC 4.8.3 toolchain. It requires `TOOLCHAIN_PATH` and a fresh `BRAIDFORGE_OUTPUT_DIR` outside the checkout. The script cleans and links into that external directory, extracts BIN/ELF/MAP, runs the ABI verifier and checks the expected BIN size and SHA-256.

From the repository root:

```sh
export TOOLCHAIN_PATH=/path/to/arm-4.8.3
export BRAIDFORGE_OUTPUT_DIR=/path/outside/repo/braidforge-build
mkdir -p "$BRAIDFORGE_OUTPUT_DIR"
tools/braids-arm/build_braidforge_1_0_1.sh
```

The legacy Recovery-only `build.sh` has been archived and is not the 1.0 recipe. This directory also contains `braidforge.mk`, `verify_abi.py` and the EBSM engine sources/data used by the link. Despite the `prototypes` path component, those linked EBSM files are operational product inputs.

For flags, linker boundaries, expected resources and validation limits, see [BUILD.md](../../BUILD.md). The build tool never accesses ST-LINK or uploads firmware.
