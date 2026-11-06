#!/usr/bin/env python3
"""Read-only preflight for a 07B3 application-only update.

Compare two fresh full-flash dumps against a verified 07B2 readback. Inspect
the existing redundant storage without changing it, then calculate the exact
full-flash image expected after erasing application sectors 16..112 and
programming the supplied 07B3 BIN. No programmer or hardware is invoked.
"""

import argparse
import hashlib
import struct
import sys
import zlib
from pathlib import Path

from prepare_installation import audit_application


FLASH_SIZE = 0x20000
PAGE_SIZE = 0x400
APP_START = 0x4000
APP_ERASE_END = 0x1C400  # End of sector 112, exclusive.
STORAGE_START = 0x1F000
BASELINE_SHA = "e06b25d201a5d13b795f4d36f9eb709f18e70d3b886d2bdfd30909fb0cee73df"
BIN_SHA = "00ca96a221463e6f8c3115d5759bca68e7c1eb24c25b0bc5b08e3fe7b15dc1d8"
ALPHABET = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_"
EMPTY_RECORD = b"\xff" * 15
REMOVED_SHAPES = frozenset((16, 21, 22, 23, 31, 36, 43, 45, 46))


def require(condition, message):
    if not condition:
        raise ValueError("STOP: " + message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def read_exact(path, size, expected_sha=None):
    data = path.read_bytes()
    require(len(data) == size, "%s: %d bytes, expected %d" %
            (path, len(data), size))
    if expected_sha is not None:
        require(digest(data) == expected_sha, "%s: unexpected SHA-256" % path)
    return data


def crc16(data):
    crc = 0xffff
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ (0x1021 if crc & 0x8000 else 0)) & 0xffff
    return crc


def record_at(page, slot):
    record = page[24 + slot * 15:24 + (slot + 1) * 15]
    if record == EMPTY_RECORD:
        return None
    require(not record[0] & 0xc0, "slot P%02d: invalid status bits" % (slot + 1))
    require(not record[12] & 0xf0, "slot P%02d: invalid name padding" % (slot + 1))
    require(struct.unpack_from("<H", record, 13)[0] ==
            crc16(bytes((slot,)) + record[:13]),
            "slot P%02d: invalid CRC-16" % (slot + 1))
    shape = record[0] & 0x3f
    timbre, color = struct.unpack_from("<HH", record, 1)
    require(shape <= 46 and timbre <= 32767 and color <= 32767,
            "slot P%02d: parameter out of range" % (slot + 1))
    packed = int.from_bytes(record[5:13], "little")
    name = "".join(ALPHABET[(packed >> (6 * i)) & 0x3f]
                   for i in range(10)).rstrip()
    return (shape, timbre, color, name)


def snapshot_bank(flash, offset, label):
    page = flash[offset:offset + PAGE_SIZE]
    require(page[:4] == b"BRSP" and
            struct.unpack_from("<H", page, 4)[0] == 1 and
            struct.unpack_from("<H", page, 6)[0] == 960 and
            page[16:20] == b"\x40\x00\x00\x00" and
            struct.unpack_from("<I", page, 20)[0] == zlib.crc32(page[:20]) and
            page[984:986] == b"\x5a\xa5",
            "%s: header/commit invalid" % label)
    require(struct.unpack_from("<I", page, 12)[0] ==
            zlib.crc32(page[24:984]), "%s: payload CRC-32 invalid" % label)
    slots = [record_at(page, slot) for slot in range(64)]
    return {"label": label, "generation": struct.unpack_from("<I", page, 8)[0],
            "payload": page[24:984], "slots": slots}


def global_bank(flash, offset, label):
    page = flash[offset:offset + PAGE_SIZE]
    require(page[:4] == b"BRGL" and
            struct.unpack_from("<H", page, 4)[0] == 1 and
            struct.unpack_from("<H", page, 6)[0] == 96 and
            page[12:20] == b"\0" * 8 and
            page[120:122] == b"\x5a\xa5" and
            struct.unpack_from("<I", page, 20)[0] ==
            zlib.crc32(page[:20] + page[24:120]),
            "%s: header/CRC/commit invalid" % label)
    return page[24:120]


def selected_bank(a, b):
    distance = (a["generation"] - b["generation"]) & 0xffffffff
    if distance == 0:
        require(a["payload"] == b["payload"],
                "snapshot banks have equal generations but different data")
        return a
    require(distance != 0x80000000, "snapshot generation order ambiguous")
    return a if distance < 0x80000000 else b


def run(args):
    baseline = read_exact(args.baseline, FLASH_SIZE, BASELINE_SHA)
    first = read_exact(args.read_a, FLASH_SIZE)
    second = read_exact(args.read_b, FLASH_SIZE)
    require(first == second, "two current full-flash reads differ")
    require(first[:STORAGE_START] == baseline[:STORAGE_START],
            "bootloader, application, or non-storage FLASH differs from verified 07B2")
    for offset, label in ((0x1F000, "Global A"), (0x1F800, "Global B")):
        require(first[offset:offset + PAGE_SIZE] ==
                baseline[offset:offset + PAGE_SIZE],
                "%s differs from verified 07B2" % label)
        require(global_bank(first, offset, label) ==
                global_bank(baseline, offset, label),
                "%s SettingsData differs" % label)
    a = snapshot_bank(first, 0x1F400, "Snapshots A")
    b = snapshot_bank(first, 0x1FC00, "Snapshots B")
    selected = selected_bank(a, b)
    require(global_bank(first, 0x1F000, "Global A")[20:40] ==
            global_bank(first, 0x1F800, "Global B")[20:40],
            "calibration copies differ")
    for slot in range(3):
        require(selected["slots"][slot] is not None,
                "P%02d is empty in selected bank" % (slot + 1))
        require(selected["slots"][slot][0] not in REMOVED_SHAPES,
                "P%02d uses a removed SHAPE" % (slot + 1))
    sounds = [record[:3] for record in selected["slots"][:3]]
    require(len(set(sounds)) == 3,
            "P01, P02, and P03 do not contain three distinct sound triples")
    app = read_exact(args.bin, 97524, BIN_SHA)
    audit = audit_application(args.elf, args.bin)
    require(audit["end_exclusive"] == "0x0801BCF4" and
            audit["size"] == len(app), "ELF/BIN audit differs")
    require(APP_START + len(app) <= APP_ERASE_END < STORAGE_START,
            "application exceeds authorized erase range")
    expected = bytearray(first)
    expected[APP_START:APP_ERASE_END] = b"\xff" * (APP_ERASE_END - APP_START)
    expected[APP_START:APP_START + len(app)] = app
    require(expected[:APP_START] == first[:APP_START] and
            expected[APP_ERASE_END:] == first[APP_ERASE_END:],
            "update plan changes FLASH outside application sectors 16..112")
    changed_pages = [i for i in range(128)
                     if first[i * PAGE_SIZE:(i + 1) * PAGE_SIZE] !=
                     baseline[i * PAGE_SIZE:(i + 1) * PAGE_SIZE]]
    print("Current FLASH: %s (two matching reads)" % digest(first))
    print("Changed pages since 07B2: %s" % changed_pages)
    print("Snapshot banks: A generation %u, B generation %u; selected %s" %
          (a["generation"], b["generation"], selected["label"]))
    for slot in range(3):
        shape, timbre, color, name = selected["slots"][slot]
        print("P%02d: SHAPE=%d TIMBRE=%d COLOR=%d stored_name=%r" %
              (slot + 1, shape, timbre, color, name))
    print("Calibration: 20 bytes identical across both globals and verified 07B2")
    print("Expected complete FLASH after 07B3: %s" % digest(expected))
    print("PASS offline only; no hardware command executed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--baseline", required=True, type=Path)
    parser.add_argument("--read-a", required=True, type=Path)
    parser.add_argument("--read-b", required=True, type=Path)
    parser.add_argument("--bin", required=True, type=Path)
    parser.add_argument("--elf", required=True, type=Path)
    args = parser.parse_args()
    try:
        run(args)
    except (OSError, ValueError) as exc:
        sys.exit(str(exc))


if __name__ == "__main__":
    main()
