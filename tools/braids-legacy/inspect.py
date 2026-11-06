#!/usr/bin/env python3
"""Read-only inspection of original Braids SettingsData flash dumps."""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys


FLASH_BASE = 0x08000000
FLASH_SIZE = 128 * 1024
STORAGE_BASE = 0x0801F000
STORAGE_OFFSET = STORAGE_BASE - FLASH_BASE
STORAGE_SIZE = 4 * 1024
PAGE_SIZE = 1024
RECORD_SIZE = 100
DATA_SIZE = 96
RECORD_COUNT = STORAGE_SIZE // RECORD_SIZE
CALIBRATION_START = 20
CALIBRATION_END = 40

# Settings::Init checks metadata for settings 0..19 in this exact order.
# Keep these bounds synchronized with braids/settings.cc:Settings::metadata_.
SETTING_LIMITS = (
    ("shape", 0, 46), ("resolution", 0, 6),
    ("sample_rate", 0, 6), ("ad_timbre", 0, 15),
    ("auto_trig", 0, 1), ("trig_delay", 0, 6),
    ("meta_modulation", 0, 1), ("pitch_range", 0, 3),
    ("pitch_octave", 0, 4), ("quantizer_scale", 0, 48),
    ("vco_flatten", 0, 1), ("vco_drift", 0, 4),
    ("signature", 0, 4), ("brightness", 0, 2),
    ("ad_attack", 0, 15), ("ad_decay", 0, 15),
    ("ad_fm", 0, 15), ("ad_color", 0, 15),
    ("ad_vca", 0, 1), ("quantizer_root", 0, 11),
)


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def load_dump(path):
    size = Path(path).stat().st_size
    if size not in (FLASH_SIZE, STORAGE_SIZE):
        raise ValueError(
            "expected exactly 131072 bytes (full flash) or 4096 bytes "
            "(storage region); got {}".format(size)
        )
    data = Path(path).read_bytes()
    if len(data) == FLASH_SIZE:
        return data, data[STORAGE_OFFSET:STORAGE_OFFSET + STORAGE_SIZE], "full_flash"
    if len(data) == STORAGE_SIZE:
        return data, data, "storage_region"
    raise ValueError(
        "expected exactly 131072 bytes (full flash) or 4096 bytes "
        "(storage region); got {}".format(len(data))
    )


def semantic_errors(data):
    errors = []
    for offset, (name, minimum, maximum) in enumerate(SETTING_LIMITS):
        value = data[offset]
        if not minimum <= value <= maximum:
            errors.append("{}={} outside {}..{}".format(
                name, value, minimum, maximum))
    if data[95] != ord("M"):
        errors.append("magic_byte is not 'M'")
    offsets = struct.unpack_from("<hh", data, 32)
    scales = struct.unpack_from("<HH", data, 36)
    for i in range(2):
        if not -8000 < offsets[i] < 8000:
            errors.append("parameter_cv_offset[{}]={} outside (-8000,8000)".format(
                i, offsets[i]))
        if scales[i] <= 16384:
            errors.append("parameter_cv_scale[{}]={} must exceed 16384".format(
                i, scales[i]))
    return errors


def inspect_record(region, index):
    start = index * RECORD_SIZE
    block = region[start:start + RECORD_SIZE]
    data = block[:DATA_SIZE]
    stored_checksum, stored_version = struct.unpack_from("<HH", block, DATA_SIZE)
    computed_checksum = sum(data) & 0xFFFF
    is_empty = block == bytes([0xFF]) * RECORD_SIZE
    storage_valid = (stored_checksum == computed_checksum and
                     stored_version == index)
    errors = semantic_errors(data) if storage_valid else []
    marquee_terminated = (0 in data[40:95]) if storage_valid else None
    address = STORAGE_BASE + start
    if is_empty:
        status = "empty"
    elif not storage_valid:
        status = "corrupt"
    elif errors:
        status = "semantic_invalid"
    else:
        status = "valid"
    return {
        "index": index,
        "address": "0x{:08X}".format(address),
        "crosses_page": address // PAGE_SIZE != (address + RECORD_SIZE - 1) // PAGE_SIZE,
        "status": status,
        "storage_valid": storage_valid,
        "stored_version": stored_version,
        "stored_checksum": "0x{:04X}".format(stored_checksum),
        "computed_checksum": "0x{:04X}".format(computed_checksum),
        "semantic_errors": errors,
        "marquee_terminated": marquee_terminated,
    }


def inspect_region(region):
    records = [inspect_record(region, i) for i in range(RECORD_COUNT)]
    valid_storage = [r["index"] for r in records if r["storage_valid"]]
    original_index = max(valid_storage) if valid_storage else None
    warnings = []
    blockers = []
    if original_index is None:
        blockers.append("no checksum-and-version-valid legacy record")
    else:
        # ParsimoniousLoad scans 39 down to 0; Settings::Init validates only
        # its first match. It does not try an older record on semantic failure.
        missing = [i for i in range(original_index + 1)
                   if not records[i]["storage_valid"]]
        if missing:
            blockers.append("non-contiguous history before original winner: {}".format(
                missing))
        tail = [r for r in records[original_index + 1:]
                if r["status"] != "empty"]
        if tail:
            interrupted_next = (len(tail) == 1 and
                                tail[0]["index"] == original_index + 1 and
                                tail[0]["stored_version"] == 0xFFFF)
            if interrupted_next:
                warnings.append("one uncommitted trailing record; original "
                                "loader selects the preceding valid record")
            else:
                blockers.append("non-erased records after original winner: {}".format(
                    [r["index"] for r in tail]))
        winner = records[original_index]
        if winner["semantic_errors"]:
            blockers.append("original winner fails Settings::Init validation; "
                            "original firmware would reset to defaults")
        if not winner["marquee_terminated"]:
            blockers.append("original winner has no NUL in marquee_text; "
                            "CheckPaques may read beyond the field")

    selected_index = original_index if not blockers else None
    selected = None
    if selected_index is not None:
        start = selected_index * RECORD_SIZE
        data = region[start:start + DATA_SIZE]
        calibration = data[CALIBRATION_START:CALIBRATION_END]
        pitch_offset, pitch_scale, fm_offset = struct.unpack_from("<iii", data, 20)
        parameter_offsets = struct.unpack_from("<hh", data, 32)
        parameter_scales = struct.unpack_from("<HH", data, 36)
        selected = {
            "index": selected_index,
            "address": records[selected_index]["address"],
            "settings_data_size": DATA_SIZE,
            "settings_data_sha256": sha256(data),
            "calibration": {
                "offsets": [CALIBRATION_START, CALIBRATION_END],
                "bytes_hex": calibration.hex(),
                "sha256": sha256(calibration),
                "original_range_checks": "passed",
                "pitch_cv_offset": pitch_offset,
                "pitch_cv_scale": pitch_scale,
                "fm_cv_offset": fm_offset,
                "parameter_cv_offset": list(parameter_offsets),
                "parameter_cv_scale": list(parameter_scales),
                "physical_accuracy": "not_verifiable_offline",
            },
        }
        warnings.append("legacy checksum is an additive 16-bit sum; it cannot "
                        "prove calibration values are uncorrupted")

    return {
        "original_selected_index": original_index,
        "selected_index": selected_index,
        "selected": selected,
        "valid_storage_indices": valid_storage,
        "semantically_valid_indices": [r["index"] for r in records
                                         if r["status"] == "valid"],
        "corrupt_indices": [r["index"] for r in records
                            if r["status"] == "corrupt"],
        "semantic_invalid_indices": [r["index"] for r in records
                                     if r["status"] == "semantic_invalid"],
        "empty_indices": [r["index"] for r in records
                          if r["status"] == "empty"],
        "records": records,
        "warnings": warnings,
        "blockers": blockers,
    }


def analyze(first_path, second_path):
    first, region, kind = load_dump(first_path)
    report = {
        "format": "braids_legacy_storage_audit_v1",
        "input": {"path": str(first_path), "kind": kind,
                  "size": len(first), "sha256": sha256(first)},
        "storage": {"base": "0x{:08X}".format(STORAGE_BASE),
                    "size": STORAGE_SIZE,
                    "sha256": sha256(region),
                    "record_size": RECORD_SIZE,
                    "record_count": RECORD_COUNT},
    }
    comparison = {"performed": second_path is not None, "match": None}
    if second_path is not None:
        second, _, second_kind = load_dump(second_path)
        comparison.update({"path": str(second_path), "kind": second_kind,
                           "size": len(second), "sha256": sha256(second)})
        comparison["match"] = first == second
        if first != second:
            if len(first) != len(second):
                comparison["first_difference"] = "different dump sizes"
            else:
                offset = next(i for i, (a, b) in enumerate(zip(first, second))
                              if a != b)
                flash_address = (FLASH_BASE + offset if kind == "full_flash"
                                 else STORAGE_BASE + offset)
                comparison["first_difference"] = {
                    "file_offset": offset,
                    "flash_address": "0x{:08X}".format(flash_address),
                }
    report["comparison"] = comparison
    report.update(inspect_region(region))
    if not comparison["performed"]:
        report["warnings"].append(
            "single dump only; acquisition has not been independently verified")
    if comparison["performed"] and not comparison["match"]:
        report["blockers"].append("independent dumps differ")
        report["selected_index"] = None
        report["selected"] = None
    report["status"] = "selected" if not report["blockers"] else "blocked"
    report["calibration_validation"] = (
        "original_parameter_ranges_passed; pitch_and_fm_not_verified_offline"
        if report["selected"] is not None else "not_selected")
    return report, region


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dump", type=Path, help="128 KiB flash or 4 KiB storage dump")
    parser.add_argument("--compare", type=Path,
                        help="second, independently acquired, byte-identical dump")
    parser.add_argument("--extract", type=Path,
                        help="create a new 96-byte SettingsData file; requires --compare")
    parser.add_argument("--report", type=Path,
                        help="create a new JSON report file (also printed to stdout)")
    args = parser.parse_args(argv)
    try:
        if (args.report is not None and args.extract is not None and
                args.report.resolve() == args.extract.resolve()):
            raise ValueError("--report and --extract must use different files")
        for output_path in (args.report, args.extract):
            if output_path is not None and output_path.exists():
                raise ValueError("output already exists: {}".format(output_path))
        if args.compare is not None and args.dump.samefile(args.compare):
            raise ValueError("--compare must be a different file, not the same inode")
        report, region = analyze(args.dump, args.compare)
        if args.extract is not None and args.compare is None:
            report["blockers"].append("--extract requires two matching dumps")
            report["selected_index"] = None
            report["selected"] = None
            report["status"] = "blocked"
            report["calibration_validation"] = "not_selected"
    except (OSError, ValueError) as exc:
        report = {"format": "braids_legacy_storage_audit_v1",
                  "status": "blocked", "blockers": [str(exc)]}
        region = None

    if report["status"] == "selected" and args.extract is not None:
        offset = report["selected_index"] * RECORD_SIZE
        data = region[offset:offset + DATA_SIZE]
        created = False
        try:
            with args.extract.open("xb") as output:
                created = True
                output.write(data)
            extracted = args.extract.read_bytes()
            if extracted != data:
                raise OSError("extracted bytes differ from the selected record")
            report["extraction"] = {
                "path": str(args.extract), "size": len(data),
                "sha256": sha256(data),
                "calibration_bytes_match": (
                    extracted[CALIBRATION_START:CALIBRATION_END] ==
                    data[CALIBRATION_START:CALIBRATION_END]),
            }
        except OSError as exc:
            if created:
                args.extract.unlink(missing_ok=True)
            report["blockers"].append("extract failed: {}".format(exc))
            report["status"] = "blocked"
            report["calibration_validation"] = "not_exported"

    rendered = json.dumps(report, indent=2, sort_keys=True) + "\n"
    print(rendered, end="")
    if args.report is not None:
        try:
            with args.report.open("x", encoding="utf-8") as output:
                output.write(rendered)
        except OSError as exc:
            print("cannot create report: {}".format(exc), file=sys.stderr)
            return 2
    if report["status"] != "selected":
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
