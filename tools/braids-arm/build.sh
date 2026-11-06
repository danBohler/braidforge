#!/bin/sh
set -eu

cd /src

# Direct targets avoid the original default upload and WAV recipes.
make -f braids/makefile \
  TOOLCHAIN_PATH=/opt/arm-4.8.3/ \
  build/braids/braids.elf build/braids/braids.bin

# The raw application image begins at 0x08004000. Keep it below 0x0801f000.
image_size=$(wc -c < build/braids/braids.bin)
if [ "$image_size" -gt 110592 ]; then
  echo "Braids BIN exceeds the 108 KiB application region: $image_size bytes" >&2
  exit 1
fi

make -f braids/bootloader/makefile \
  TOOLCHAIN_PATH=/opt/arm-4.8.3/ \
  build/braids_bootloader/braids_bootloader.elf
