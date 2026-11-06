#!/usr/bin/env python3
"""Decode a 152-byte halted-MCU RAM read of profile_07b5::report.

Offline only: this program never opens a programmer or a device.
"""

import argparse
import json
from pathlib import Path
import struct


def decode(raw):
    if len(raw) != 152:
        raise ValueError("report must be exactly 152 bytes")
    words = struct.unpack("<38I", raw)
    if words[0] != 0x42354250 or words[1] != 1 or words[4] != 18000:
        raise ValueError("unexpected report magic, version or budget")
    names = ("INHR steady", "FMBS steady", "original steady", "shape change")
    categories = {}
    for index, name in enumerate(names):
        count, low, high, maximum, over = words[11 + 5 * index:16 + 5 * index]
        total = (high << 32) | low
        categories[name] = {
            "count": count, "mean_cycles": total / count if count else None,
            "max_cycles": maximum, "max_shape": words[7 + index],
            "blocks_over_18000": over,
        }
    result = {
        "counter_available": bool(words[2]), "counter_read_cost": words[3],
        "last_shape": words[5], "categories": categories,
        "underruns": words[31], "stack_reserved_bytes": words[32],
        "stack_painted_bytes": words[33],
        "stack_deepest_touched_bytes": words[34],
        "stack_low_guard_intact": bool(words[35]),
        "minimum_sampled_msp": "0x%08x" % words[36],
        "reset_request": words[37],
    }
    if not result["counter_available"] or not result["stack_low_guard_intact"]:
        result["valid_for_acceptance"] = False
    else:
        result["valid_for_acceptance"] = True
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path, help="raw 152-byte memory dump")
    args = parser.parse_args()
    print(json.dumps(decode(args.report.read_bytes()), indent=2))


if __name__ == "__main__":
    main()
