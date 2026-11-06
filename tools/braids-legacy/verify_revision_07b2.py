#!/usr/bin/env python3
"""Prepare and compare full STM32 FLASH images offline. No hardware access."""

import argparse
import hashlib
import json
from pathlib import Path
import shutil

from prepare_installation import audit_application


FLASH_SIZE = 0x20000
APP_START = 0x4000
APP_END = 0x1F000
BASELINE_SHA256 = "0057003e259dd15bd755040b04e42b13fb3ba466cf972d49fb60a74c5bb152de"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def require(ok, reason):
    if not ok:
        raise ValueError("STOP: " + reason)


def read(path, size=None):
    data = Path(path).read_bytes()
    if size is not None:
        require(len(data) == size,
                "%s has %d bytes, expected %d" % (path, len(data), size))
    return data


def images(before, app):
    erased = bytearray(before)
    erased[APP_START:APP_END] = b"\xff" * (APP_END - APP_START)
    programmed = bytearray(erased)
    programmed[APP_START:APP_START + len(app)] = app
    return {"before": before, "erased": bytes(erased),
            "programmed": bytes(programmed)}


def prepare(args):
    require(not args.out.exists(), "output directory already exists")
    before = read(args.baseline, FLASH_SIZE)
    require(sha(before) == BASELINE_SHA256, "07B1 installed baseline differs")
    audit = audit_application(args.elf, args.bin)
    app = read(args.bin)
    require(APP_START + len(app) <= APP_END, "application exceeds 0x0801F000")
    expected = images(before, app)
    require(expected["programmed"][:APP_START] == before[:APP_START] and
            expected["programmed"][APP_END:] == before[APP_END:],
            "bootloader or storage changed")
    args.out.mkdir(parents=True)
    shutil.copyfile(args.bin, args.out / "braids.bin")
    shutil.copyfile(args.elf, args.out / "braids.elf")
    shutil.copyfile(args.map, args.out / "braids.map")
    (args.out / "flash.before.bin").write_bytes(before)
    (args.out / "application.previous.bin").write_bytes(
        before[APP_START:APP_END])
    (args.out / "flash.after.bin").write_bytes(expected["programmed"])
    manifest = {
        "purpose": "07B2 offline reference; no device commands",
        "application": audit,
        "stages": {name: sha(data) for name, data in expected.items()},
        "files": {name: {"size": (args.out / name).stat().st_size,
                         "sha256": sha((args.out / name).read_bytes())}
                  for name in ("braids.bin", "braids.elf", "braids.map",
                               "application.previous.bin",
                               "flash.before.bin", "flash.after.bin")},
    }
    (args.out / "manifest.json").write_text(
        json.dumps(manifest, sort_keys=True, indent=2) + "\n")
    print("PREPARED", args.out, manifest["stages"]["programmed"])


def check(args):
    package = args.package
    manifest = json.loads((package / "manifest.json").read_text())
    for name, expected in manifest["files"].items():
        data = read(package / name, expected["size"])
        require(sha(data) == expected["sha256"], "package changed: " + name)
    before = read(package / "flash.before.bin", FLASH_SIZE)
    require(sha(before) == BASELINE_SHA256, "baseline changed")
    audit = audit_application(package / "braids.elf", package / "braids.bin")
    require(audit == manifest["application"], "application audit changed")
    expected = images(before, read(package / "braids.bin"))[args.stage]
    require(sha(expected) == manifest["stages"][args.stage],
            "expected stage hash changed")
    actual = read(args.readback, FLASH_SIZE)
    if actual != expected:
        offset = next(i for i in range(FLASH_SIZE)
                      if actual[i] != expected[i])
        raise ValueError("STOP: first difference at 0x%08X: %02X != %02X" %
                         (0x08000000 + offset, actual[offset], expected[offset]))
    print("PASS", args.stage, sha(actual))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("prepare")
    p.add_argument("--baseline", type=Path, required=True)
    p.add_argument("--bin", type=Path, required=True)
    p.add_argument("--elf", type=Path, required=True)
    p.add_argument("--map", type=Path, required=True)
    p.add_argument("--out", type=Path, required=True)
    p = sub.add_parser("check")
    p.add_argument("--package", type=Path, required=True)
    p.add_argument("--stage", choices=("before", "erased", "programmed"),
                   required=True)
    p.add_argument("--readback", type=Path, required=True)
    args = parser.parse_args()
    try:
        {"prepare": prepare, "check": check}[args.command](args)
    except (OSError, ValueError) as exc:
        parser.exit(2, str(exc) + "\n")


if __name__ == "__main__":
    main()
