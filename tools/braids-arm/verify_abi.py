#!/usr/bin/env python3
"""Verify EBSM object layout and adjacent MacroOscillator fields from DWARF."""
import argparse
import re
import subprocess
import sys

parser = argparse.ArgumentParser()
parser.add_argument("--readelf", default="arm-none-eabi-readelf")
parser.add_argument("elf")
args = parser.parse_args()
try:
    info = subprocess.check_output(
        [args.readelf, "--debug-dump=info", args.elf], text=True)
except (OSError, subprocess.CalledProcessError) as error:
    print("Unable to inspect ELF ABI:", error, file=sys.stderr)
    sys.exit(2)
lines = info.splitlines()
sizes = []
pairs = []
for index, line in enumerate(lines):
    if "DW_AT_name" in line and line.rstrip().endswith(": EbmbSampleEngine"):
        for row in lines[index + 1:index + 5]:
            match = re.search(r"DW_AT_byte_size\s*:\s*(\d+)", row)
            if match:
                sizes.append(int(match.group(1)))
                break
    if "DW_AT_name" in line and line.rstrip().endswith(": ebsm_"):
        locations = []
        for row in lines[index + 1:index + 20]:
            match = re.search(r"DW_AT_data_member_location:\s*(\d+)", row)
            if match:
                locations.append(int(match.group(1)))
        if len(locations) >= 2:
            pairs.append(tuple(locations[:2]))
ok = bool(sizes and pairs) and len(set(sizes)) == 1 and all(
    next_location - location == sizes[0]
    for location, next_location in pairs
)
print("EbmbSampleEngine sizes=%s; MacroOscillator ebsm_/shape_=%s; %s" %
      (sizes, pairs, "PASS" if ok else "FAIL"))
sys.exit(0 if ok else 1)
