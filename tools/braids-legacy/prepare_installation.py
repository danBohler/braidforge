#!/usr/bin/env python3
"""Prepare and verify offline microBraids Rev 2 first-installation evidence.

This tool has no programmer, USB, serial, ST-LINK or hardware interface. Its
outputs are reference/staging data, not a command to write an entire image.
"""

import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import struct
import sys
import zlib


HERE = Path(__file__).resolve().parent
SPEC = importlib.util.spec_from_file_location("braids_legacy_inspector", HERE / "inspect.py")
legacy = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(legacy)

FLASH_BASE = 0x08000000
APP_BASE = 0x08004000
STORAGE_BASE = 0x0801F000
FLASH_LIMIT = 0x08020000
PAGE_SIZE = 1024
REMOVED_SHAPES = {16, 21, 22, 23, 31, 36, 43, 45, 46}
PAGES = (("global_a", 0x0801F000), ("snapshot_a", 0x0801F400),
         ("global_b", 0x0801F800), ("snapshot_b", 0x0801FC00))


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def ensure(condition, message):
    if not condition:
        raise ValueError(message)


def section_bytes(elf, section):
    offset, size = section[4], section[5]
    ensure(offset + size <= len(elf), "ELF section exceeds file")
    return elf[offset:offset + size]


def audit_application(elf_path, bin_path):
    elf = elf_path.read_bytes()
    image = bin_path.read_bytes()
    ensure(len(elf) >= 52 and elf[:5] == b"\x7fELF\x01" and elf[5] == 1,
           "application ELF must be 32-bit little-endian")
    header = struct.unpack_from("<16sHHIIIIIHHHHHH", elf)
    ensure(header[1] == 2 and header[2] == 40 and header[4] == APP_BASE,
           "ELF type, ARM machine or entry address is not the expected application")
    phoff, shoff = header[5], header[6]
    phentsize, phcount = header[9], header[10]
    shentsize, shcount, names_index = header[11], header[12], header[13]
    ensure(phentsize == 32 and shentsize == 40 and 0 < shcount <= 256 and
           names_index < shcount and phoff + phentsize * phcount <= len(elf) and
           shoff + shentsize * shcount <= len(elf), "invalid ELF tables")
    sections = [struct.unpack_from("<IIIIIIIIII", elf, shoff + i * shentsize)
                for i in range(shcount)]
    names = section_bytes(elf, sections[names_index])
    named = {}
    for section in sections:
        offset = section[0]
        ensure(offset < len(names), "invalid ELF section name offset")
        end = names.find(b"\0", offset)
        ensure(end >= 0, "unterminated ELF section name")
        name = names[offset:end].decode("ascii", "replace")
        if section[2] & 2:  # SHF_ALLOC
            ensure(name in (".text", ".data", ".bss"),
                   "unexpected allocated section: " + name)
        named[name] = section
    ensure(all(name in named for name in (".text", ".data", ".bss")),
           "missing application section")
    text, data, bss = (named[name] for name in (".text", ".data", ".bss"))
    ensure(text[3] == APP_BASE and text[1] == 1 and data[1] == 1 and
           bss[1] == 8 and data[3] == 0x20000000,
           "unexpected application section addresses or types")
    data_lma = None
    load_segments = []
    elf_direct_programming_unsafe = False
    for i in range(phcount):
        segment = struct.unpack_from("<IIIIIIII", elf, phoff + i * phentsize)
        if segment[0] == 1 and segment[4]:
            physical_start, file_size = segment[3], segment[4]
            physical_end = physical_start + file_size
            load_segments.append({"physical_start": "0x%08X" % physical_start,
                                  "physical_end_exclusive": "0x%08X" % physical_end,
                                  "file_size": file_size})
            if physical_start < APP_BASE or physical_end > STORAGE_BASE:
                elf_direct_programming_unsafe = True
        if segment[0] == 1 and segment[2] == data[3]:
            data_lma = segment[3]
            ensure(segment[4] == data[5], "ELF data segment size mismatch")
    ensure(data_lma == text[3] + text[5], "ELF data load image is not contiguous")
    ensure(image == section_bytes(elf, text) + section_bytes(elf, data),
           "BIN differs from ELF loadable .text and .data bytes")
    end = APP_BASE + len(image)
    ensure(len(image) > 0 and end <= STORAGE_BASE,
           "application image overlaps the 0x0801F000 settings boundary")
    ensure(data[3] + data[5] + bss[5] <= 0x20005000,
           "ELF static RAM exceeds STM32F103CB 20 KiB")
    return {"base": "0x%08X" % APP_BASE, "end_exclusive": "0x%08X" % end,
            "size": len(image), "sha256": sha256(image),
            "margin_to_settings": STORAGE_BASE - end,
            "text_size": text[5], "data_size": data[5], "bss_size": bss[5],
            "static_ram": data[5] + bss[5],
            "elf_load_segments": load_segments,
            "elf_direct_programming_unsafe": elf_direct_programming_unsafe}


def crc32(data):
    return zlib.crc32(data) & 0xffffffff


def legacy_first_global(index):
    start = index * 100
    end = start + 99
    first = "global_a" if start > 1023 else "global_b"
    if first == "global_b" and start <= 3071 and end >= 2048:
        first = "global_a"
    page_start = 0 if first == "global_a" else 2048
    ensure(end < page_start or start >= page_start + PAGE_SIZE,
           "first global page would erase the selected legacy record")
    return first


def global_page(data, generation, complete=False, committed=False):
    ensure(len(data) == 96, "SettingsData must be exactly 96 bytes")
    page = bytearray(b"\xff" * PAGE_SIZE)
    page[0:4] = b"BRGL"
    struct.pack_into("<HHIII", page, 4, 1, 96, generation, 0, 0)
    page[24:120] = data
    struct.pack_into("<I", page, 20, crc32(page[:20] + page[24:120]))
    page[124:126] = b"\x3c\xc3"  # migration intent, outside CRC
    if complete:
        page[122:124] = b"\x5a\xa5"
    if committed:
        page[120:122] = b"\x5a\xa5"
    return bytes(page)


def snapshot_page(generation, committed=False):
    page = bytearray(b"\xff" * PAGE_SIZE)
    page[0:4] = b"BRSP"
    struct.pack_into("<HHII", page, 4, 1, 960, generation,
                     crc32(page[24:984]))
    page[16] = 64
    page[17:20] = b"\0\0\0"
    struct.pack_into("<I", page, 20, crc32(page[:20]))
    if committed:
        page[984:986] = b"\x5a\xa5"
    return bytes(page)


def verify_page(name, page, data, generation, complete, committed):
    ensure(len(page) == PAGE_SIZE, "bad page size: " + name)
    ensure(u16(page, 4) == 1 and u32(page, 8) == generation,
           "bad version/generation: " + name)
    if name.startswith("global"):
        ensure(page[:4] == b"BRGL" and u16(page, 6) == 96 and
               page[12:20] == b"\0" * 8 and page[24:120] == data and
               u32(page, 20) == crc32(page[:20] + page[24:120]) and
               page[124:126] == b"\x3c\xc3" and
               page[122:124] == (b"\x5a\xa5" if complete else b"\xff\xff"),
               "global page validation failed: " + name)
        commit_offset, used_end = 120, 126
    else:
        ensure(page[:4] == b"BRSP" and u16(page, 6) == 960 and
               u32(page, 12) == crc32(page[24:984]) and page[16] == 64 and
               page[17:20] == b"\0" * 3 and
               u32(page, 20) == crc32(page[:20]) and
               page[24:984] == b"\xff" * 960,
               "snapshot page validation failed: " + name)
        commit_offset, used_end = 984, 986
    ensure(page[commit_offset:commit_offset + 2] ==
           (b"\x5a\xa5" if committed else b"\xff\xff"),
           "bad commit marker: " + name)
    ensure(page[used_end:] == b"\xff" * (PAGE_SIZE - used_end),
           "unexpected trailing page data: " + name)


def prepare(first_path, second_path, elf_path, bin_path, output_dir):
    ensure(first_path.resolve() != second_path.resolve() and
           not first_path.samefile(second_path),
           "two dumps must be independently acquired files")
    report, region = legacy.analyze(first_path, second_path)
    ensure(report["input"]["kind"] == "full_flash" and
           report["comparison"]["match"] is True,
           "two byte-identical full 128 KiB dumps are required")
    ensure(report["status"] == "selected", "legacy inspection blocked: " +
           "; ".join(report["blockers"]))
    original = first_path.read_bytes()
    initial_sp, reset_vector = struct.unpack_from("<II", original)
    ensure(0x20000000 < initial_sp <= 0x20005000 and
           reset_vector & 1 and FLASH_BASE <= (reset_vector & ~1) < APP_BASE,
           "original STM32 bootloader vectors are absent or implausible")
    # Never reinterpret an already migrated or interrupted region as legacy.
    for name, address in PAGES:
        page = region[address - STORAGE_BASE:address - STORAGE_BASE + PAGE_SIZE]
        if name.startswith("global"):
            footprint = (page[:4] == b"BRGL" or
                         page[120:122] == b"\x5a\xa5" or
                         page[122:124] == b"\x5a\xa5" or
                         page[124:126] == b"\x3c\xc3")
        else:
            footprint = page[:4] == b"BRSP" or page[984:986] == b"\x5a\xa5"
        ensure(not footprint, "new/partial storage footprint at " + name)
    index = report["selected_index"]
    settings = region[index * 100:index * 100 + 96]
    ensure(settings[0] not in REMOVED_SHAPES,
           "legacy global SHAPE is removed in this firmware; preserve and diagnose")
    app = audit_application(elf_path, bin_path)
    first_global = legacy_first_global(index)
    second_global = "global_b" if first_global == "global_a" else "global_a"
    generations = {first_global: 0, second_global: 1,
                   "snapshot_a": 0, "snapshot_b": 1}
    stage = {}
    final = {}
    for name, _ in PAGES:
        if name.startswith("global"):
            stage[name] = global_page(settings, generations[name])
            final[name] = global_page(settings, generations[name], True, True)
        else:
            stage[name] = snapshot_page(generations[name])
            final[name] = snapshot_page(generations[name], True)
        verify_page(name, stage[name], settings, generations[name], False, False)
        verify_page(name, final[name], settings, generations[name],
                    name.startswith("global"), True)
        ensure(stage[name][:24] == final[name][:24], "header changes after commit")
        if name.startswith("global"):
            ensure(stage[name][24:120] == final[name][24:120] == settings,
                   "SettingsData changed")
    manifest = {
        "format": "braids_microbraids_rev2_offline_install_v1",
        "purpose": "offline staging and readback evidence; not an installation command",
        "source": {"first_sha256": report["input"]["sha256"],
                   "second_sha256": report["comparison"]["sha256"],
                   "original_bootloader_sha256": sha256(original[:APP_BASE - FLASH_BASE]),
                   "storage_sha256": report["storage"]["sha256"],
                   "selected_index": index,
                   "selected_address": report["selected"]["address"],
                   "settings_sha256": sha256(settings),
                   "calibration_sha256": sha256(settings[20:40]),
                   "shape": settings[0]},
        "application": app,
        "order": [first_global, second_global, "snapshot_a", "snapshot_b",
                  "global_a_complete_marker", "global_b_complete_marker"],
        "pages": {},
        "blocked_operations": ["mass_erase", "upload_jtag", "audio_update",
                               "RDP_change", "automatic_SAVE"],
    }
    combined = b"".join(final[name] for name, _ in PAGES)
    ensure(len(combined) == 4096 and
           combined[24:120] == combined[2072:2168] == settings and
           combined[44:64] == combined[2092:2112] == settings[20:40],
           "final image does not preserve SettingsData/calibration")
    ensure(not output_dir.exists(), "output directory already exists")
    output_dir.mkdir(parents=True)
    try:
        for name, address in PAGES:
            for phase, content in (("stage", stage[name]), ("expected", final[name])):
                filename = name + "." + phase + ".bin"
                with (output_dir / filename).open("xb") as file:
                    file.write(content)
                ensure((output_dir / filename).read_bytes() == content,
                       "output readback mismatch: " + filename)
                manifest["pages"].setdefault(name, {"address": "0x%08X" % address,
                                                    "generation": generations[name]})[
                    phase + "_sha256"] = sha256(content)
        with (output_dir / "settings.bin").open("xb") as file:
            file.write(settings)
        with (output_dir / "storage.expected.bin").open("xb") as file:
            file.write(combined)
        manifest["storage_expected_sha256"] = sha256(combined)
        (output_dir / "manifest.json").write_text(
            json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        ensure((output_dir / "settings.bin").read_bytes() == settings and
               (output_dir / "storage.expected.bin").read_bytes() == combined,
               "output readback mismatch")
    except Exception:
        shutil.rmtree(output_dir)
        raise
    return manifest


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("first", type=Path, help="first full 128 KiB read")
    parser.add_argument("second", type=Path, help="independent full 128 KiB read")
    parser.add_argument("--app-elf", type=Path, required=True)
    parser.add_argument("--app-bin", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True,
                        help="new directory for offline evidence")
    args = parser.parse_args(argv)
    try:
        manifest = prepare(args.first, args.second, args.app_elf,
                           args.app_bin, args.output_dir)
    except (OSError, ValueError, KeyError, struct.error) as error:
        print("BLOCKED: " + str(error), file=sys.stderr)
        return 2
    print(json.dumps(manifest, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    sys.exit(main())
