#!/bin/sh
set -eu
repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
cd "$repo_root"
: "${TOOLCHAIN_PATH:=/opt/arm-4.8.3/}"
: "${BUILD_ROOT:=build/}"
make -o braids/resources.cc -o braids/resources.h -f braids/makefile \
  TOOLCHAIN_PATH="$TOOLCHAIN_PATH" BUILD_ROOT="$BUILD_ROOT" \
  'CPPFLAGS=-fno-exceptions -fno-rtti -fstack-usage' bin -j4
bin="${BUILD_ROOT%/}/braids/braids.bin"
size=$(wc -c < "$bin")
[ "$size" -eq 99200 ] || { echo "Unexpected Recovery BIN size: $size" >&2; exit 1; }
actual=$(sha256sum "$bin" | cut -d ' ' -f 1)
expected=973bd2e1072ac576fed563a1cf804c64e2134f85036ee14251533f203878c656
[ "$actual" = "$expected" ] || { echo "Recovery BIN SHA mismatch: $actual" >&2; exit 1; }
printf 'Recovery BIN PASS: %s bytes, SHA-256 %s\n' "$size" "$actual"
