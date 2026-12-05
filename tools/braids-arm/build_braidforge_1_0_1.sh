#!/bin/sh
set -eu
repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
: "${TOOLCHAIN_PATH:?Set TOOLCHAIN_PATH to ARM GCC 4.8.3 (20140228)}"
: "${BRAIDFORGE_OUTPUT_DIR:?Set BRAIDFORGE_OUTPUT_DIR to a fresh directory outside the repository}"
case "$BRAIDFORGE_OUTPUT_DIR" in
  "$repo_root"|"$repo_root"/*) echo "Output directory must be outside the repository" >&2; exit 2 ;;
esac
[ -x "$TOOLCHAIN_PATH/bin/arm-none-eabi-g++" ] || { echo "ARM GCC 4.8.3 not found under TOOLCHAIN_PATH" >&2; exit 2; }
[ -x "$TOOLCHAIN_PATH/bin/arm-none-eabi-objcopy" ] || { echo "arm-none-eabi-objcopy not found" >&2; exit 2; }
[ -x "$TOOLCHAIN_PATH/bin/arm-none-eabi-size" ] || { echo "arm-none-eabi-size not found" >&2; exit 2; }
mkdir -p "$BRAIDFORGE_OUTPUT_DIR"
case "$(find "$BRAIDFORGE_OUTPUT_DIR" -mindepth 1 -maxdepth 1 -print -quit)" in
  "") ;;
  *) echo "Output directory must be empty: $BRAIDFORGE_OUTPUT_DIR" >&2; exit 2 ;;
esac
build_root="$BRAIDFORGE_OUTPUT_DIR/build/"
mkdir -p "$build_root"
cd "$repo_root"
make -f tools/braids-arm/braidforge.mk \
  TOOLCHAIN_PATH="$TOOLCHAIN_PATH/" \
  BUILD_ROOT="$build_root" \
  'CPPFLAGS=-fno-exceptions -fno-rtti' clean
make -f tools/braids-arm/braidforge.mk \
  TOOLCHAIN_PATH="$TOOLCHAIN_PATH/" \
  BUILD_ROOT="$build_root" \
  'CPPFLAGS=-fno-exceptions -fno-rtti' bin -j4
elf="${build_root}braids/braids.elf"
map="${build_root}braids/braids.map"
bin="$BRAIDFORGE_OUTPUT_DIR/braidforge-1.0.1.bin"
"$TOOLCHAIN_PATH/bin/arm-none-eabi-objcopy" -O binary "$elf" "$bin"
"$TOOLCHAIN_PATH/bin/arm-none-eabi-size" "$elf"
python3 "$repo_root/tools/braids-arm/verify_abi.py" --readelf "$TOOLCHAIN_PATH/bin/arm-none-eabi-readelf" "$elf"
size=$(wc -c < "$bin")
[ "$size" -eq 108120 ] || { echo "Unexpected BIN size: $size" >&2; exit 1; }
actual=$(sha256sum "$bin" | cut -d ' ' -f 1)
expected=d39844afbfd4213d3dab8b12f6b5a9b9ab33c06295c93274019035f4e306e1e3
[ "$actual" = "$expected" ] || { echo "BIN SHA mismatch: $actual" >&2; exit 1; }
cp "$elf" "$BRAIDFORGE_OUTPUT_DIR/braidforge-1.0.1.elf"
cp "$map" "$BRAIDFORGE_OUTPUT_DIR/braidforge-1.0.1.map"
printf 'BRAIDFORGE 1.0.1 PASS: %s bytes, SHA-256 %s\n' "$size" "$actual"
printf 'ELF: %s\nMAP: %s\n' "$BRAIDFORGE_OUTPUT_DIR/braidforge-1.0.1.elf" "$BRAIDFORGE_OUTPUT_DIR/braidforge-1.0.1.map"
