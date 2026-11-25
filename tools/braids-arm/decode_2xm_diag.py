#!/usr/bin/env python3
"""Decode a 252-byte halted-MCU dump of profile_07b5::report."""
import json
import struct
import sys
from pathlib import Path

raw = Path(sys.argv[1]).read_bytes()
if len(raw) != 252:
    raise SystemExit("expected exactly 252 bytes")
w = struct.unpack("<63I", raw)
if w[0] != 0x42354250 or w[1] != 2 or w[5] != 18000:
    raise SystemExit("unexpected magic, version or cycle budget")
names = ("2XM ID 50", "WTx4 control ID 40", "other originals", "shape change")
def stats(start):
    out = {}
    for i, name in enumerate(names):
        n, lo, hi, maximum, over = w[start + 5*i:start + 5*i + 5]
        out[name] = {"count": n, "mean_cycles": ((hi << 32) | lo) / n if n else None,
                     "max_cycles": maximum, "over_18000": over}
    return out
irq_count, irq_lo, irq_hi, irq_max = w[53:57]
print(json.dumps({
    "counter_available": bool(w[2]), "counter_read_cost": w[3],
    "marker_overhead_min": w[4], "cycles_total_block": stats(12),
    "cycles_osc_render": stats(32), "underruns": w[52],
    "irq_24_sample_blocks": {"count": irq_count,
      "mean_cycles": ((irq_hi << 32) | irq_lo) / irq_count if irq_count else None,
      "max_cycles": irq_max},
    "stack_reserved": w[57], "stack_painted": w[58],
    "stack_deepest_touched": w[59], "low_guard_intact": bool(w[60]),
    "minimum_sampled_msp": hex(w[61]), "reset_request": hex(w[62])
}, indent=2))
