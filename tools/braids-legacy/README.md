# Braids original storage: offline inspection

`inspect.py` only reads input files. It accepts a raw 128 KiB STM32F103xB flash
dump starting at `0x08000000`, or a 4 KiB dump of `0x0801F000–0x0801FFFF`.
It has no hardware or flash-programming code. Python 3.8+ and the standard
library are sufficient.

The original `Storage<0x8020000, 4>` uses 1 KiB pages and 100-byte records:
96 bytes of `SettingsData`, a little-endian additive checksum and a
little-endian record index. There are 40 slots, followed by 96 unused bytes.
The tool reads the slots as one continuous stream. Slots 10, 20 and 30 cross
page boundaries. `ParsimoniousLoad` searches from index 39 down to 0 and
selects the highest index with matching checksum and version. `Settings::Init`
then validates that one record; it does not search for an older semantically
valid record after a validation failure.

The tool reports the original winner separately from its **safe selection**.
It blocks automatic selection if the history is not a contiguous prefix,
if unexpected data remains after the winner, if the original winner fails
`Settings::Init` checks, or if its 55-byte marquee has no NUL terminator.
One unfinished next record with an erased version halfword is reported as a
warning. These extra gates prevent an ambiguous or unsafe extraction; they do
not describe additional checks performed by the original firmware.

For a selected record, the tool reports SHA-256 of the full input, storage
region, and exact 96-byte data. It reports the 20 calibration bytes at offsets
20–39 verbatim, their SHA-256, and the values decoded from those bytes. The
original firmware checks only the two parameter CV offsets and scales.
Pitch and FM calibration accuracy cannot be established from a dump alone.
The additive checksum can miss compensating corruption. A matching pair of
dumps confirms repeatable acquisition, not historical correctness.

## Usage with synthetic data

The following example creates two synthetic, identical 4 KiB files in `/tmp`.
Record 10 crosses the `F000/F400` page boundary. These files are demonstration
fixtures, not independent hardware backups.

```sh
python3 - <<'PY'
from pathlib import Path
region = bytearray(b'\xff' * 4096)
template = bytearray(96)
template[36:40] = (32768).to_bytes(2, 'little') * 2
template[95] = ord('M')
for index in range(11):
    data = bytearray(template)
    data[0] = index
    start = index * 100
    region[start:start + 96] = data
    region[start + 96:start + 98] = sum(data).to_bytes(2, 'little')
    region[start + 98:start + 100] = index.to_bytes(2, 'little')
Path('/tmp/braids-synthetic-a.bin').write_bytes(region)
Path('/tmp/braids-synthetic-b.bin').write_bytes(region)
PY
python3 tools/braids-legacy/inspect.py /tmp/braids-synthetic-a.bin \
  --compare /tmp/braids-synthetic-b.bin \
  --report /tmp/braids-synthetic-report.json \
  --extract /tmp/braids-synthetic-settings.bin
```

The report is JSON on standard output and, if requested, in a **new** report
file. It lists each slot, checksums, valid/corrupt/empty indices, the original
winner, the safe selection, warnings and blockers. Exit status 2 means that
no automatic extraction is permitted. `--extract` requires two byte-identical
files at distinct paths and creates a new 96-byte output; existing output
files are never overwritten. Full-flash and storage-only dumps cannot be
mixed in one comparison.

## Future µBraids backup protocol — not executed by this tool

1. Identify the actual MCU and flash size by a read-only method. Confirm that
   the installed hardware uses this Braids layout; do not assume that the
   independent OLED controller shares the STM32 flash.
2. Before any firmware installation or erase, acquire **two separate reads**
   of the entire 128 KiB flash into distinct files. Keep the acquisition
   commands read-only. The repository's `image_jtag` recipe uses `dump_image`,
   while the default `upload_combo_jtag` recipe invokes mass erase: do not
   substitute one for the other. Do not use a write, erase or unlock command
   in the backup procedure.
3. Compare both complete files with this tool. Record their SHA-256 values,
   device identity, acquisition date and software versions. Retain both raw
   dumps unchanged and a separately extracted 4 KiB storage copy. Keep a
   second backup on independent media.
4. Review the selected record, all warnings and the exact 20 calibration
   bytes. A blocked report requires manual investigation; it is not permission
   to reset calibration or choose an older record automatically.
5. Verify that the chosen read method actually works on the specific µBraids
   before planning any installation. If a verified full backup is unavailable,
   stop the migration. No hardware behavior is proven by these offline tests.

The audio bootloader is not a backup channel: its `ProgramPage` advances from
`0x08004000` without a storage-bound check. Any future audio update must be
checked separately for size and address range. The default JTAG upload path
also requires separate review because it invokes mass erase. Neither update
path is used by this tool.

The tool does not implement migration, global storage, snapshot initialization,
flash writes or a flashing workflow.
