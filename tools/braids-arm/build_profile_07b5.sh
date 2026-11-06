#!/bin/sh
# Offline build only. The output is intentionally separate from build/braids.
set -eu

if [ "$#" -ne 1 ]; then
  echo "usage: $0 NEW_OUTPUT_DIRECTORY" >&2
  exit 2
fi
case "$1" in
  /*) output=$1 ;;
  *) echo "output directory must be absolute" >&2; exit 2 ;;
esac
if [ -e "$output" ]; then
  echo "refusing to reuse existing output directory: $output" >&2
  exit 2
fi
mkdir -m 700 "$output"

docker run --rm --network none --user "$(id -u):$(id -g)" \
  -v "$PWD:/src:ro" -v "$output:/out" braids-arm-audit:4.8.3 \
  sh -c 'set -eu
    make -f braids/makefile TOOLCHAIN_PATH=/opt/arm-4.8.3/ \
      BUILD_ROOT=/out/build/ \
      PROJECT_CONFIGURATION="-DBRAIDS_PROFILE_07B5 -fstack-usage -Wno-error" \
      /out/build/braids/braids.elf /out/build/braids/braids.bin \
      > /out/build.log 2>&1
    /opt/arm-4.8.3/bin/arm-none-eabi-size -A \
      /out/build/braids/braids.elf > /out/sections.txt
    /opt/arm-4.8.3/bin/arm-none-eabi-nm -n \
      /out/build/braids/braids.elf > /out/symbols.txt'

python3 - "$output" <<'PY'
import hashlib
import json
import pathlib
import sys

out = pathlib.Path(sys.argv[1])
image = (out / "build/braids/braids.bin").read_bytes()
symbols = (out / "symbols.txt").read_text().splitlines()
names = ("_ZN6braids12profile_07b56reportE", "_sstack", "_estack", "_sbss", "_ebss")
found = {}
for line in symbols:
    fields = line.split()
    if len(fields) == 3 and any(name in fields[2] for name in names):
        found[fields[2]] = "0x" + fields[0]
if names[0] not in found:
    raise SystemExit("profile report symbol is not linked")
if not all(any(name == key for key in found) for name in names[1:]):
    raise SystemExit("stack boundary symbols are missing")
if len(image) > 110592:
    raise SystemExit("profile image exceeds application flash boundary")
manifest = {
    "purpose": "offline diagnostic candidate; not installed",
    "application_address": "0x08004000",
    "size": len(image),
    "sha256": hashlib.sha256(image).hexdigest(),
    "last_sector": (0x4000 + len(image) - 1) // 1024,
    "symbols": found,
}
(out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
print(json.dumps(manifest, indent=2))
PY
