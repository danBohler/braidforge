#!/usr/bin/env python3
"""Offline-only package sealing and full-Flash stage comparison for 07B.1.

This program reads/writes ordinary files. It never invokes a programmer.
"""

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import sys


FLASH_BASE = 0x08000000
FLASH_SIZE = 0x20000
PAGE_SIZE = 0x400
APP_OFFSET = 0x4000
STORAGE_OFFSET = 0x1F000
PAGES = (
    ("global_a", 124, 120, 122),
    ("global_b", 126, 120, 122),
    ("snapshot_a", 125, 984, None),
    ("snapshot_b", 127, 984, None),
)
ORDER = ("global_a", "global_b", "snapshot_a", "snapshot_b")
STAGES = ("original", "application_erased", "application",
          "global_a_erased", "global_a_stage", "global_a_commit",
          "global_b_erased", "global_b_stage", "global_b_commit",
          "snapshot_a_erased", "snapshot_a_stage", "snapshot_a_commit",
          "snapshot_b_erased", "snapshot_b_stage", "snapshot_b_commit",
          "complete_a", "complete_b")


def digest(data):
    return hashlib.sha256(data).hexdigest()


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read_exact(path, size):
    data = Path(path).read_bytes()
    require(len(data) == size, "%s: expected %d bytes, got %d" %
            (path, size, len(data)))
    return data


def expected(original, app, bundle, stage):
    require(stage in STAGES, "unknown stage: " + stage)
    result = bytearray(original)
    if stage == "original":
        return bytes(result)
    app_last_page = (APP_OFFSET + len(app) + PAGE_SIZE - 1) // PAGE_SIZE
    result[APP_OFFSET:app_last_page * PAGE_SIZE] = b"\xff" * (
        app_last_page * PAGE_SIZE - APP_OFFSET)
    if stage == "application_erased":
        return bytes(result)
    result[APP_OFFSET:APP_OFFSET + len(app)] = app
    if stage == "application":
        return bytes(result)
    for name in ORDER:
        _, page_index, commit_offset, _ = next(p for p in PAGES if p[0] == name)
        result[page_index * PAGE_SIZE:(page_index + 1) * PAGE_SIZE] = (
            b"\xff" * PAGE_SIZE)
        if stage == name + "_erased":
            return bytes(result)
        image = bytearray(read_exact(bundle / (name + ".stage.bin"), PAGE_SIZE))
        result[page_index * PAGE_SIZE:(page_index + 1) * PAGE_SIZE] = image
        if stage == name + "_stage":
            return bytes(result)
        image[commit_offset:commit_offset + 2] = b"\x5a\xa5"
        result[page_index * PAGE_SIZE:(page_index + 1) * PAGE_SIZE] = image
        if stage == name + "_commit":
            return bytes(result)
    result[124 * PAGE_SIZE + 122:124 * PAGE_SIZE + 124] = b"\x5a\xa5"
    if stage == "complete_a":
        return bytes(result)
    result[126 * PAGE_SIZE + 122:126 * PAGE_SIZE + 124] = b"\x5a\xa5"
    return bytes(result)


def verify_inputs(bundle, original):
    manifest = json.loads((bundle / "manifest.json").read_text())
    require(manifest["source"]["first_sha256"] == digest(original) ==
            manifest["source"]["second_sha256"],
            "original backup hash differs from migration manifest")
    app = (bundle / "braids.bin").read_bytes()
    require(len(app) == manifest["application"]["size"] and
            digest(app) == manifest["application"]["sha256"] and
            APP_OFFSET + len(app) <= STORAGE_OFFSET,
            "application does not match manifest or exceeds storage boundary")
    settings = read_exact(bundle / "settings.bin", 96)
    record = original[STORAGE_OFFSET + 16 * 100:
                      STORAGE_OFFSET + 16 * 100 + 96]
    require(settings == record and
            digest(settings) == manifest["source"]["settings_sha256"] and
            digest(settings[20:40]) ==
            manifest["source"]["calibration_sha256"],
            "SettingsData/calibration differs from original record 16")
    for name, _, _, _ in PAGES:
        for phase in ("stage", "expected"):
            data = read_exact(bundle / (name + "." + phase + ".bin"),
                              PAGE_SIZE)
            require(digest(data) == manifest["pages"][name][phase + "_sha256"],
                    name + " " + phase + " hash differs from manifest")
    require(read_exact(bundle / "storage.expected.bin", 4096) ==
            expected(original, app, bundle, "complete_b")[STORAGE_OFFSET:],
            "final storage differs from staged sequence")
    return app


def seal(bundle, original_path, app_path, elf_path, map_path):
    require(not (bundle / "package_manifest.json").exists(),
            "package already sealed")
    original = read_exact(original_path, FLASH_SIZE)
    app = Path(app_path).read_bytes()
    shutil.copyfile(app_path, bundle / "braids.bin")
    shutil.copyfile(elf_path, bundle / "braids.elf")
    shutil.copyfile(map_path, bundle / "braids.map")
    require(verify_inputs(bundle, original) == app,
            "copied application changed")
    final = expected(original, app, bundle, "complete_b")
    (bundle / "flash.expected.bin").write_bytes(final)
    files = sorted(p.name for p in bundle.iterdir() if p.is_file() and
                   p.name != "package_manifest.json")
    package = {
        "purpose": "07B.1 offline reference; no device commands",
        "original_sha256": digest(original),
        "files": {name: {"size": (bundle / name).stat().st_size,
                         "sha256": digest((bundle / name).read_bytes())}
                  for name in files},
        "stages": {stage: digest(expected(original, app, bundle, stage))
                   for stage in STAGES},
    }
    (bundle / "package_manifest.json").write_text(
        json.dumps(package, indent=2, sort_keys=True) + "\n")
    return package


def check(bundle, original_path, stage, readback_path):
    original = read_exact(original_path, FLASH_SIZE)
    package = json.loads((bundle / "package_manifest.json").read_text())
    require(digest(original) == package["original_sha256"],
            "original backup differs from sealed package")
    for name, entry in package["files"].items():
        data = (bundle / name).read_bytes()
        require(len(data) == entry["size"] and digest(data) == entry["sha256"],
                "package file changed: " + name)
    app = verify_inputs(bundle, original)
    target = expected(original, app, bundle, stage)
    require(digest(target) == package["stages"][stage],
            "stage calculation changed: " + stage)
    actual = read_exact(readback_path, FLASH_SIZE)
    if actual != target:
        position = next(i for i, pair in enumerate(zip(actual, target))
                        if pair[0] != pair[1])
        raise ValueError("STOP at 0x%08X: read 0x%02X, expected 0x%02X" %
                         (FLASH_BASE + position, actual[position],
                          target[position]))
    return digest(actual)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    seal_parser = sub.add_parser("seal")
    seal_parser.add_argument("bundle", type=Path)
    seal_parser.add_argument("original", type=Path)
    seal_parser.add_argument("app_bin", type=Path)
    seal_parser.add_argument("app_elf", type=Path)
    seal_parser.add_argument("app_map", type=Path)
    check_parser = sub.add_parser("check")
    check_parser.add_argument("bundle", type=Path)
    check_parser.add_argument("original", type=Path)
    check_parser.add_argument("stage", choices=STAGES)
    check_parser.add_argument("readback", type=Path)
    args = parser.parse_args()
    try:
        if args.command == "seal":
            output = seal(args.bundle, args.original, args.app_bin,
                          args.app_elf, args.app_map)
            print("SEALED " + output["files"]["flash.expected.bin"]["sha256"])
        else:
            print("PASS %s %s" %
                  (args.stage, check(args.bundle, args.original,
                                     args.stage, args.readback)))
    except (OSError, ValueError, KeyError) as error:
        print("FAIL: " + str(error), file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
