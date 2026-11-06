#!/usr/bin/env python3
"""Offline-only preflight for a 07B5 trial; no device or programmer access."""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "braids-legacy"))
from verify_revision_07b3 import (  # noqa: E402
    global_bank, selected_bank, snapshot_bank,
)

FLASH_SIZE = 0x20000
APP_OFFSET = 0x4000
STORAGE_OFFSET = 0x1f000
PAGE = 1024
OLD_SHA = "490892d5941ca70df3a833045025019b5bea971563f49c380bdb55303392b9fc"
RELEASE_SHA = "31419d84e9c08ea8aaf0740dc0e8d35ac89838d02d86e3b8daf248f48e745e00"
ORIGINAL_SHA = "be3d4c4efe4dd636a039a04ea26a943acb52a6161f0c54eec45a0c7dba1c55c5"
TRUSTED_07B41_SHA = "b1617751a9b9a7da69ee568ef4240d6cd43a516602a51938c232048c4050d158"


def check(condition, message):
    if not condition:
        raise ValueError("STOP: " + message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read(path, expected_size=None, expected_sha=None):
    data = path.read_bytes()
    if expected_size is not None:
        check(len(data) == expected_size, "wrong size: %s" % path)
    if expected_sha is not None:
        check(sha(data) == expected_sha, "wrong SHA-256: %s" % path)
    return data


def build_image(before, app, last_sector):
    check(16 <= last_sector <= 123, "erase sector touches storage or bootloader")
    check(APP_OFFSET + len(app) <= STORAGE_OFFSET, "application exceeds FLASH limit")
    check((APP_OFFSET + len(app) - 1) // PAGE <= last_sector,
          "erase range does not cover application")
    erased = bytearray(before)
    end = (last_sector + 1) * PAGE
    erased[APP_OFFSET:end] = b"\xff" * (end - APP_OFFSET)
    final = bytearray(erased)
    final[APP_OFFSET:APP_OFFSET + len(app)] = app
    check(final[:APP_OFFSET] == before[:APP_OFFSET] and
          final[STORAGE_OFFSET:] == before[STORAGE_OFFSET:] and
          final[end:STORAGE_OFFSET] == before[end:STORAGE_OFFSET],
          "plan changes protected area")
    return bytes(erased), bytes(final)


def run(args):
    check(not args.output.exists(), "output directory already exists")
    a = read(args.read_a, FLASH_SIZE)
    b = read(args.read_b, FLASH_SIZE)
    check(a == b, "two independent full reads differ")
    original = read(args.original_backup, FLASH_SIZE, ORIGINAL_SHA)
    trusted = read(args.trusted_07b41, FLASH_SIZE, TRUSTED_07B41_SHA)
    check(a[:APP_OFFSET] == original[:APP_OFFSET],
          "bootloader differs from verified original")
    check(a[:APP_OFFSET] == trusted[:APP_OFFSET],
          "bootloader differs from verified 07B4.1 readback")
    old = read(args.installed_bin, expected_sha=OLD_SHA)
    release = read(args.release_bin, expected_sha=RELEASE_SHA)
    profile_manifest = json.loads(args.profile_manifest.read_text())
    profile = read(args.profile_manifest.parent / "build/braids/braids.bin",
                   expected_sha=profile_manifest["sha256"])
    source = old if args.source == "07b41" else profile
    check(a[APP_OFFSET:APP_OFFSET + len(source)] == source,
          "installed application does not match selected source")
    check(a[0:8] != b"\xff" * 8, "bootloader vector is erased")
    # Earlier 07B2 occupied sector 113, which may contain harmless stale
    # bytes after the shorter 07B4.1 BIN. The first 07B5 erase removes it.
    upper_start = 0x1c800 if args.source == "07b41" else 0x1cc00
    check(a[upper_start:STORAGE_OFFSET] == b"\xff" * (STORAGE_OFFSET - upper_start),
          "unexpected contents in upper application area")
    ga = global_bank(a, 0x1f000, "Global A")
    gb = global_bank(a, 0x1f800, "Global B")
    global_gen_a = struct.unpack_from("<I", a, 0x1f008)[0]
    global_gen_b = struct.unpack_from("<I", a, 0x1f808)[0]
    global_distance = (global_gen_a - global_gen_b) & 0xffffffff
    check(global_distance != 0x80000000 and
          (global_distance != 0 or ga == gb), "global generation conflict")
    check(ga[20:40] == gb[20:40], "global calibration copies differ")
    check(ga[20:40] == global_bank(trusted, 0x1f000, "Trusted Global A")[20:40],
          "calibration differs from verified 07B4.1")
    sa = snapshot_bank(a, 0x1f400, "Snapshots A")
    sb = snapshot_bank(a, 0x1fc00, "Snapshots B")
    selected = selected_bank(sa, sb)
    for slot in (0, 1, 2, 3, 4, 5, 8):
        check(selected["slots"][slot] is not None,
              "required P%02d is empty" % (slot + 1))
    occupied = [i + 1 for i, record in enumerate(selected["slots"])
                if record is not None]
    check(all(record is None or record[0] <= 46
              for record in selected["slots"]),
          "existing preset contains a 07B5-only shape")
    source_last = (APP_OFFSET + len(source) - 1) // PAGE
    result = {"pretrial_flash_sha256": sha(a), "source": args.source,
              "installed_bin_sha256": sha(source),
              "occupied_slots": occupied, "snapshot_generation_A": sa["generation"],
              "snapshot_generation_B": sb["generation"],
              "global_generation_A": global_gen_a,
              "global_generation_B": global_gen_b,
              "selected_snapshot_bank": selected["label"],
              "global_calibration_sha256": sha(ga[20:40]), "images": {}}
    artifacts = {}
    for label, image in (("release", release), ("profile", profile),
                         ("rollback", old)):
        last = max(source_last, (APP_OFFSET + len(image) - 1) // PAGE)
        erased, final = build_image(a, image, last)
        artifacts[label] = (erased, final)
        result["images"][label] = {
            "bin_sha256": sha(image), "bin_size": len(image),
            "erase_sectors": [16, last],
            "erased_flash_sha256": sha(erased), "final_flash_sha256": sha(final),
        }
    args.output.mkdir(parents=True, mode=0o700)
    for label, (erased, final) in artifacts.items():
        (args.output / (label + "_expected_erased.bin")).write_bytes(erased)
        (args.output / (label + "_expected_final.bin")).write_bytes(final)
    (args.output / "manifest.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))
    print("PASS offline only; no programmer or device invoked")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--read-a", required=True, type=Path)
    parser.add_argument("--read-b", required=True, type=Path)
    parser.add_argument("--original-backup", required=True, type=Path)
    parser.add_argument("--trusted-07b41", required=True, type=Path)
    parser.add_argument("--installed-bin", required=True, type=Path)
    parser.add_argument("--release-bin", required=True, type=Path)
    parser.add_argument("--profile-manifest", required=True, type=Path)
    parser.add_argument("--source", choices=("07b41", "profile"), default="07b41")
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    try:
        run(args)
    except (OSError, ValueError) as exc:
        parser.exit(2, str(exc) + "\n")


if __name__ == "__main__":
    main()
