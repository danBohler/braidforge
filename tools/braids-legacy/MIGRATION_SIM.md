# Braids global storage and migration simulation

`Migration::Advance()` is an **offline simulator only** and never uses STM32
FLASH registers. Current `Settings::Init()` can read the new format, but it
does not run this migration. Do not install the simulator as migration firmware.

## Global page format, version 1

The simulator maps global A to `0x0801F000` and global B to `0x0801F800`.
Each page is 1,024 bytes. All multibyte values are little endian.

| Offset | Size | Meaning |
| ---: | ---: | --- |
| 0 | 4 | `BRGL` |
| 4 | 2 | format version `1` |
| 6 | 2 | SettingsData size `96` |
| 8 | 4 | generation, modulo 2³² |
| 12 | 4 | flags, zero |
| 16 | 4 | reserved, zero |
| 20 | 4 | CRC-32/ISO-HDLC of bytes 0–19 followed by bytes 24–119 |
| 24 | 96 | unmodified original SettingsData, including calibration at 44–63 in the page |
| 120 | 2 | final commit halfword `0xA55A` |
| 122 | 2 | optional migration-complete marker `0xA55A`; erased until both snapshot banks validate |
| 124 | 2 | write-intent marker `0xC33C`, programmed before copying data |
| 126 | 898 | unused, excluded from validation |

The CRC protects every meaningful byte except the final commit marker. A
partially written page is invalid until that marker is programmed. Saving
erases only the inactive global bank, checks all erased halfwords, writes the
intent marker, streams the 96 data bytes, writes and verifies the header,
checks its CRC, and programs
the commit marker last. Equal generations with different data, or generations
exactly half a counter cycle apart, are conflicts. A later global save rejects
any change in calibration bytes 20–39 of SettingsData. After migration, later
global saves propagate the completion marker to the new page before its commit.

## Simulated migration

`Migration::Advance()` requires the selected legacy record index and its exact
96 data bytes from a separately verified backup. It performs one step per
call, so a restart repeats the inspection before continuing:

1. Validate the legacy record and copy it to the global page that does not
   overlap any of its 100 source bytes. This includes records 10, 20 and 30.
2. Validate the first global copy; write the second from the backup bytes.
3. Only after both global copies validate, initialize snapshot A as 64 erased
   15-byte slots, with header CRC and final commit.
4. Validate snapshot A; initialize snapshot B the same way at the next
   generation. Both snapshot pages use the existing snapshot format.
5. Once both snapshot pages validate and contain only empty slots, program the
   completion marker on global A, then global B. Each marker is verified. A
   restart after either marker write resumes without erasing any snapshot page.

`Inspect()` reports legacy, interrupted legacy, one or two confirmed global
banks, one confirmed snapshot bank, two snapshots awaiting completion markers,
completed new storage, damaged completed storage, invalid storage, or a bank
conflict. A valid new global bank takes priority over old records. Records
intersecting a recognizable new global page are never accepted as old records.
An interrupted erase or torn intent halfword may still be indistinguishable
from older data, so
`Advance()` also requires exact externally backed-up SettingsData and rejects
ambiguous histories.

| State | Meaning | Simulated recovery |
| --- | --- | --- |
| `kLegacy` | Old winner and history validate | Start only with verified backup bytes and index |
| `kInterrupted` | Old winner survives a partial first write | Retry with the same backup evidence |
| `kGlobalSingle` | One committed global copy | Write the other global page |
| `kGlobalPair` | Two committed global copies | Initialize snapshot A |
| `kSnapshotSingle` | One committed empty snapshot bank | Initialize the other |
| `kSnapshotPairUnmarked` | Both empty banks validate | Write global completion markers |
| `kNew` | Both formats complete and at least one completion marker exists | Use new readers; no migration write |
| `kNewDamaged` | Completed storage has a damaged copy | Read the surviving bank; block snapshot reinitialization |
| `kInvalid`, `kConflict` | No trustworthy winner or contradictory banks | Stop and use external backup/manual diagnosis |

If one completed global bank is damaged but both snapshots still validate,
`Advance()` can rebuild that global copy from the verified 96-byte backup;
the surviving marked global bank remains untouched until the replacement is
committed. A damaged snapshot bank after completion is never initialized by
this migration routine, even if the other snapshot bank is valid.

An interrupted first erase can destroy earlier legacy history. The simulator
accepts missing earlier records only if they overlap the selected first
global target and the backed-up latest record remains valid and byte-identical.
It rejects a later checksum/version-valid legacy record, inconsistent history
elsewhere, conflicting new banks, and mismatched backup data. A committed
global copy is retained while the other global page is written. A committed
snapshot copy is retained while the other snapshot page is written.
If a cut leaves no new marker and the legacy history still looks complete,
`Inspect()` reports legacy: that state is indistinguishable from a never-started
migration, and restarting with the same verified backup is safe.

After a completion marker is present, a missing or corrupt snapshot bank
returns an ambiguous/damaged state. The remaining valid snapshot bank may be
read by the normal snapshot reader, but migration will not erase either page.
Recovery of both damaged snapshot pages requires a separate procedure and a
backup. A malformed global marker also blocks writes.

`Migration::LegacyWritePermitted()` always returns false. In the current
firmware, `Settings::Save()`, `Settings::Reset()` and `Settings::Calibrate()`
also return errors without writing; the legacy writer is unreachable from
these application paths. Before any physical migration, a separate procedure
must validate recovery across reboot, prove the physical backend and stack,
and verify two independent 128 KiB dumps with `inspect.py`. No installation is
safe until that work is complete.

Historically, the original call chain was `Settings::Init()` →
`ParsimoniousLoad()` and `Settings::Save()` → `ParsimoniousSave()`; invalid data
could lead to `Reset()` and loss of calibration. The current protected
`Settings::Init()` does not write on invalid data or call that legacy writer.
This historical risk remains relevant when evaluating older firmware and
external programming recipes.

The completion marker is outside the global CRC and is programmed only after
both snapshots validate. It protects against mistaken reinitialization after
completion, provided at least one valid global marker survives. Simultaneous
damage to both global banks or both markers cannot be resolved from flash
alone and requires the external dump. `Advance()` remains an explicit offline
migration operation; it is not a boot-time action.

With GCC ARM 4.8.3, a forced link of migration, global storage and snapshot
writer uses 107,376 flash bytes and ends at `0x0801E370`, leaving 3,216 bytes
before `0x0801F000`. The normal firmware link discards these uncalled
functions. Static RAM remains 20,308 bytes, leaving 172 bytes. The measured
simulator call frames reach roughly 270 bytes on the deepest migration path;
caller frames, interrupt nesting and a future real FLASH driver are not
included. The 512-byte stack reservation is not proven sufficient.
