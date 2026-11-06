#include "braids/storage_migration_sim.h"

#include "braids/snapshot_codec.h"

namespace braids {
namespace storage_migration_sim {
namespace {

uint16_t Read16(const uint8_t* p) {
  return static_cast<uint16_t>(p[0]) |
      (static_cast<uint16_t>(p[1]) << 8);
}

bool Same96(const uint8_t* a, const uint8_t* b) {
  for (uint8_t i = 0; i < global_storage::kDataSize; ++i) {
    if (a[i] != b[i]) return false;
  }
  return true;
}

bool StorageValid(const uint8_t* region, uint8_t index) {
  const uint8_t* p = region + static_cast<uint16_t>(index) * 100;
  uint16_t sum = 0;
  for (uint8_t i = 0; i < 96; ++i) sum += p[i];
  return Read16(p + 96) == sum && Read16(p + 98) == index;
}

bool Erased(const uint8_t* p, uint16_t length) {
  for (uint16_t i = 0; i < length; ++i) {
    if (p[i] != 0xff) return false;
  }
  return true;
}

bool TouchesPage(uint8_t record_index, global_storage::Bank bank) {
  uint16_t start = static_cast<uint16_t>(record_index) * 100;
  uint16_t end = start + 99;
  uint16_t page_start = bank == global_storage::kBankA ? 0 : 2048;
  return start < page_start + 1024 && end >= page_start;
}

bool GlobalFootprint(const uint8_t* page) {
  return (page[0] == 'B' && page[1] == 'R' &&
          page[2] == 'G' && page[3] == 'L') ||
      Read16(page + global_storage::kCommitOffset) == 0xa55a ||
      global_storage::HasMigrationCompleteMarker(page, 1024) ||
      Read16(page + global_storage::kMigrationIntentOffset) == 0xc33c;
}

bool SnapshotFootprint(const uint8_t* page) {
  return page[0] == 'B' && page[1] == 'R' &&
      page[2] == 'S' && page[3] == 'P';
}

bool MarkerMalformed(const uint8_t* page) {
  uint16_t marker = Read16(page + global_storage::kMigrationCompleteOffset);
  return marker != 0xffff && marker != 0xa55a;
}

}  // namespace

bool Migration::BackendsMatch() const {
  return region_ &&
      global_backend_.PageView(global_storage::kBankA) == region_ &&
      global_backend_.PageView(global_storage::kBankB) == region_ + 2048 &&
      snapshot_backend_.PageView(snapshot_reader::kBankA) == region_ + 1024 &&
      snapshot_backend_.PageView(snapshot_reader::kBankB) == region_ + 3072;
}

State Migration::Inspect() const {
  if (!BackendsMatch()) return kInvalid;
  bool global_a = global_storage::ValidatePage(region_, 1024, 0);
  bool global_b = global_storage::ValidatePage(region_ + 2048, 1024, 0);
  global_storage::Reader globals;
  if (globals.OpenMemory(region_, region_ + 2048, 1024) ==
      global_storage::kOpenConflict) return kConflict;
  bool snapshot_a = snapshot_codec::ValidatePage(
      region_ + 1024, 1024, 0, 0) == snapshot_codec::kOk;
  bool snapshot_b = snapshot_codec::ValidatePage(
      region_ + 3072, 1024, 0, 0) == snapshot_codec::kOk;
  snapshot_reader::Reader snapshots;
  if (snapshots.OpenMemory(region_ + 1024, region_ + 3072, 1024) ==
      snapshot_reader::kOpenConflict) return kConflict;
  if ((global_a && MarkerMalformed(region_)) ||
      (global_b && MarkerMalformed(region_ + 2048))) return kConflict;
  bool marked =
      (global_a && global_storage::HasMigrationCompleteMarker(region_, 1024)) ||
      (global_b && global_storage::HasMigrationCompleteMarker(
          region_ + 2048, 1024));
  if (marked && (!snapshot_a || !snapshot_b || !global_a || !global_b))
    return kNewDamaged;
  if (global_a && global_b && snapshot_a && snapshot_b)
    return marked ? kNew : kSnapshotPairUnmarked;
  if (global_a && global_b && (snapshot_a || snapshot_b))
    return kSnapshotSingle;
  if (global_a && global_b) return kGlobalPair;
  if (global_a || global_b)
    return snapshot_a || snapshot_b ? kNewDamaged : kGlobalSingle;
  if (snapshot_a || snapshot_b) return kConflict;
  if (SnapshotFootprint(region_ + 1024) ||
      SnapshotFootprint(region_ + 3072)) return kNewDamaged;
  bool footprint_a = GlobalFootprint(region_);
  bool footprint_b = GlobalFootprint(region_ + 2048);
  for (int i = 39; i >= 0; --i) {
    if (StorageValid(region_, static_cast<uint8_t>(i))) {
      if ((footprint_a && TouchesPage(static_cast<uint8_t>(i),
                                      global_storage::kBankA)) ||
          (footprint_b && TouchesPage(static_cast<uint8_t>(i),
                                      global_storage::kBankB))) continue;
      const uint8_t* data = region_ + static_cast<uint16_t>(i) * 100;
      if (LegacyEvidenceMatches(static_cast<uint8_t>(i), data, false))
        return footprint_a || footprint_b ? kInterrupted : kLegacy;
      if (LegacyEvidenceMatches(static_cast<uint8_t>(i), data, true))
        return kInterrupted;
      return kInvalid;
    }
  }
  return footprint_a || footprint_b ? kNewDamaged : kInvalid;
}

bool Migration::LegacyEvidenceMatches(uint8_t index, const uint8_t* data,
                                      bool allow_interrupted_history) const {
  if (!data || index >= global_storage::kLegacyRecordCount ||
      (GlobalFootprint(region_) &&
       TouchesPage(index, global_storage::kBankA)) ||
      (GlobalFootprint(region_ + 2048) &&
       TouchesPage(index, global_storage::kBankB)) ||
      !global_storage::ValidateLegacyRecord(region_, index) ||
      !Same96(region_ + static_cast<uint16_t>(index) * 100, data)) return false;
  global_storage::Bank target = global_storage::kNoBank;
  if (!global_storage::FirstBankForLegacy(index, &target)) return false;
  for (uint8_t i = 0; i < index; ++i) {
    if (!StorageValid(region_, i) &&
        !(allow_interrupted_history && TouchesPage(i, target))) return false;
  }
  bool uncommitted_next = false;
  for (uint8_t i = index + 1; i < 40; ++i) {
    const uint8_t* record = region_ + static_cast<uint16_t>(i) * 100;
    // A later checksum/version-valid record overrides the supplied evidence.
    if (StorageValid(region_, i)) return false;
    if (Erased(record, 100)) continue;
    if (allow_interrupted_history && TouchesPage(i, target)) continue;
    if (i == index + 1 && !uncommitted_next &&
        Read16(record + 98) == 0xffff && !StorageValid(region_, i)) {
      uncommitted_next = true;
      continue;
    }
    return false;
  }
  return true;
}

bool Migration::SnapshotEmpty(snapshot_reader::Bank bank) const {
  const uint8_t* page = snapshot_backend_.PageView(bank);
  if (snapshot_codec::ValidatePage(page, 1024, 0, 0) != snapshot_codec::kOk)
    return false;
  return Erased(page + snapshot_codec::kPayloadOffset,
                snapshot_codec::kPayloadSize);
}

StepResult Migration::InitializeSnapshot(snapshot_reader::Bank bank,
                                          uint32_t generation) {
  if (!snapshot_backend_.ErasePage(bank)) return kStepWriteFailure;
  for (uint16_t offset = 0; offset < 1024; offset += 2) {
    uint16_t actual = 0;
    if (!snapshot_backend_.ReadHalfword(bank, offset, &actual) ||
        actual != 0xffff) return kStepWriteFailure;
  }
  const uint8_t* page = snapshot_backend_.PageView(bank);
  uint8_t header[snapshot_codec::kHeaderSize];
  snapshot_codec::EncodePageHeader(
      generation, page + snapshot_codec::kPayloadOffset, header);
  for (uint16_t offset = 0; offset < snapshot_codec::kHeaderSize;
       offset += 2) {
    uint16_t value = Read16(header + offset);
    uint16_t actual = 0;
    if (!snapshot_backend_.ProgramHalfword(bank, offset, value) ||
        !snapshot_backend_.ReadHalfword(bank, offset, &actual) ||
        actual != value) return kStepWriteFailure;
  }
  if (snapshot_codec::ValidatePageContent(page, 1024, 0, 0) !=
      snapshot_codec::kOk) return kStepWriteFailure;
  uint16_t actual = 0;
  if (!snapshot_backend_.ProgramHalfword(
          bank, snapshot_codec::kCommitOffset, 0xa55a) ||
      !snapshot_backend_.ReadHalfword(
          bank, snapshot_codec::kCommitOffset, &actual) ||
      actual != 0xa55a ||
      snapshot_codec::ValidatePage(page, 1024, 0, 0) != snapshot_codec::kOk) {
    return kStepWriteFailure;
  }
  snapshot_reader::Reader reopened;
  if (reopened.OpenMemory(region_ + 1024, region_ + 3072, 1024) !=
          snapshot_reader::kOpenReady || reopened.selected_bank() != bank ||
      reopened.generation() != generation) return kStepConflict;
  return kStepProgress;
}

StepResult Migration::Advance(uint8_t expected_index,
                               const uint8_t expected_data[96]) {
  if (!BackendsMatch()) return kStepBackendMismatch;
  if (!expected_data || expected_index >= 40) return kStepInvalidEvidence;
  if (SnapshotFootprint(region_ + 1024) ||
      SnapshotFootprint(region_ + 3072)) {
    // New snapshot pages without a confirmed global copy cannot be treated
    // as old records. The cases with confirmed globals are handled below.
    if (!global_storage::ValidatePage(region_, 1024, 0) &&
        !global_storage::ValidatePage(region_ + 2048, 1024, 0))
      return kStepAmbiguous;
  }
  bool global_a = global_storage::ValidatePage(region_, 1024, 0);
  bool global_b = global_storage::ValidatePage(region_ + 2048, 1024, 0);
  if ((global_a && MarkerMalformed(region_)) ||
      (global_b && MarkerMalformed(region_ + 2048))) return kStepConflict;
  bool completed =
      (global_a && global_storage::HasMigrationCompleteMarker(region_, 1024)) ||
      (global_b && global_storage::HasMigrationCompleteMarker(
          region_ + 2048, 1024));
  bool snapshot_a = snapshot_codec::ValidatePage(
      region_ + 1024, 1024, 0, 0) == snapshot_codec::kOk;
  bool snapshot_b = snapshot_codec::ValidatePage(
      region_ + 3072, 1024, 0, 0) == snapshot_codec::kOk;
  if (completed && (!snapshot_a || !snapshot_b)) return kStepAmbiguous;
  global_storage::Reader globals;
  global_storage::OpenResult opened = globals.OpenBackend(global_backend_);
  if (opened == global_storage::kOpenConflict) return kStepConflict;
  if (!global_a && !global_b) {
    if (snapshot_a || snapshot_b) return kStepAmbiguous;
    if (!LegacyEvidenceMatches(expected_index, expected_data, true))
      return kStepInvalidEvidence;
    global_storage::SaveResult result = global_storage::PrepareFirst(
        global_backend_, &globals, region_, expected_index);
    return result == global_storage::kSaveOk ? kStepProgress : kStepWriteFailure;
  }
  if (opened != global_storage::kOpenReady ||
      !Same96(globals.data(), expected_data)) return kStepInvalidEvidence;
  if (!global_a || !global_b) {
    if ((snapshot_a || snapshot_b) &&
        !(completed && snapshot_a && snapshot_b)) return kStepAmbiguous;
    global_storage::SaveResult result = global_storage::Save(
        global_backend_, &globals, expected_data);
    return result == global_storage::kSaveOk ? kStepProgress : kStepWriteFailure;
  }
  if (!Same96(region_ + global_storage::kDataOffset, expected_data) ||
      !Same96(region_ + 2048 + global_storage::kDataOffset, expected_data))
    return kStepInvalidEvidence;
  snapshot_reader::Reader snapshots;
  snapshot_reader::OpenResult snapshot_status = snapshots.OpenMemory(
      region_ + 1024, region_ + 3072, 1024);
  if (snapshot_status == snapshot_reader::kOpenConflict) return kStepConflict;
  if (snapshot_a && snapshot_b) {
    if (!completed && (!SnapshotEmpty(snapshot_reader::kBankA) ||
                       !SnapshotEmpty(snapshot_reader::kBankB)))
      return kStepAmbiguous;
    if (!global_storage::HasMigrationCompleteMarker(region_, 1024))
      return global_storage::MarkMigrationComplete(
          global_backend_, global_storage::kBankA) ?
          kStepProgress : kStepWriteFailure;
    if (!global_storage::HasMigrationCompleteMarker(region_ + 2048, 1024))
      return global_storage::MarkMigrationComplete(
          global_backend_, global_storage::kBankB) ?
          kStepProgress : kStepWriteFailure;
    return kStepComplete;
  }
  if (!snapshot_a && !snapshot_b) {
    return InitializeSnapshot(snapshot_reader::kBankA, 0);
  }
  if (snapshot_status != snapshot_reader::kOpenReady ||
      !SnapshotEmpty(snapshots.selected_bank())) return kStepConflict;
  snapshot_reader::Bank target = snapshot_a ? snapshot_reader::kBankB :
                                             snapshot_reader::kBankA;
  return InitializeSnapshot(target, snapshots.generation() + 1);
}

}  // namespace storage_migration_sim
}  // namespace braids
