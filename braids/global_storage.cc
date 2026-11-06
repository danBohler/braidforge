#include "braids/global_storage.h"

#include "braids/snapshot_codec.h"

namespace braids {
namespace global_storage {
namespace {

uint16_t Read16(const uint8_t* p) {
  return static_cast<uint16_t>(p[0]) |
      (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t Read32(const uint8_t* p) {
  return static_cast<uint32_t>(Read16(p)) |
      (static_cast<uint32_t>(Read16(p + 2)) << 16);
}

void Write16(uint8_t* p, uint16_t n) {
  p[0] = static_cast<uint8_t>(n);
  p[1] = static_cast<uint8_t>(n >> 8);
}

void Write32(uint8_t* p, uint32_t n) {
  Write16(p, static_cast<uint16_t>(n));
  Write16(p + 2, static_cast<uint16_t>(n >> 16));
}

uint32_t ContentCrc(const uint8_t* header, const uint8_t* data) {
  uint32_t crc = 0xffffffffUL;
  for (uint8_t i = 0; i < 20; ++i) {
    crc = snapshot_codec::Crc32IsoHdlcUpdate(crc, header[i]);
  }
  for (uint8_t i = 0; i < kDataSize; ++i) {
    crc = snapshot_codec::Crc32IsoHdlcUpdate(crc, data[i]);
  }
  return crc ^ 0xffffffffUL;
}

bool EqualData(const uint8_t* a, const uint8_t* b) {
  for (uint8_t i = 0; i < kDataSize; ++i) {
    if (a[i] != b[i]) return false;
  }
  return true;
}

bool DisjointPages(const uint8_t* a, const uint8_t* b) {
  uintptr_t x = reinterpret_cast<uintptr_t>(a);
  uintptr_t y = reinterpret_cast<uintptr_t>(b);
  return x && y && (x < y ? y - x : x - y) >= kPageSize;
}

bool SourceOverlapsPage(const uint8_t* source, const uint8_t* page) {
  uintptr_t x = reinterpret_cast<uintptr_t>(source);
  uintptr_t y = reinterpret_cast<uintptr_t>(page);
  return x < y + kPageSize && y < x + kDataSize;
}

bool LegacyValidImpl(const uint8_t* region, uint8_t index) {
  if (!region || index >= kLegacyRecordCount) return false;
  const uint8_t* record = region + static_cast<uint16_t>(index) *
                                  kLegacyRecordSize;
  uint16_t sum = 0;
  for (uint8_t i = 0; i < kDataSize; ++i) sum += record[i];
  if (Read16(record + 96) != sum || Read16(record + 98) != index ||
      record[95] != 'M') return false;
  // Same editable-setting and CV limits checked by Settings::Init().
  static const uint8_t limits[20] = {
    46, 6, 6, 15, 1, 6, 1, 3, 4, 48,
    1, 4, 4, 2, 15, 15, 15, 15, 1, 11
  };
  for (uint8_t i = 0; i < 20; ++i) {
    if (record[i] > limits[i]) return false;
  }
  for (uint8_t i = 0; i < 2; ++i) {
    int16_t offset = static_cast<int16_t>(Read16(record + 32 + i * 2));
    if (offset <= -8000 || offset >= 8000 ||
        Read16(record + 36 + i * 2) <= 16384) return false;
  }
  bool terminated = false;
  for (uint8_t i = 40; i < 95; ++i) {
    if (record[i] == 0) terminated = true;
  }
  if (!terminated) return false;
  return true;
}

enum ProgramResult { kProgramOk, kProgramFailed, kProgramReadbackFailed };

ProgramResult Program(PageBackend& backend, Bank bank, uint16_t offset,
                      uint16_t value) {
  if (!backend.ProgramHalfword(bank, offset, value)) return kProgramFailed;
  uint16_t actual = 0;
  if (!backend.ReadHalfword(bank, offset, &actual) || actual != value) {
    return kProgramReadbackFailed;
  }
  return kProgramOk;
}

SaveResult WriteNew(PageBackend& backend, Reader* reader, Bank target,
                    const uint8_t* source, uint32_t generation,
                    bool migration_complete) {
  const uint8_t* a = backend.PageView(kBankA);
  const uint8_t* b = backend.PageView(kBankB);
  const uint8_t* destination = backend.PageView(target);
  if (!reader || !source || !DisjointPages(a, b) ||
      SourceOverlapsPage(source, destination)) return kSaveInvalidArgument;
  if (!backend.ErasePage(target)) return kSaveEraseFailure;
  for (uint16_t offset = 0; offset < kPageSize; offset += 2) {
    uint16_t value = 0;
    if (!backend.ReadHalfword(target, offset, &value) || value != 0xffff) {
      return kSaveEraseVerifyFailure;
    }
  }
  // Write intent before any copied SettingsData byte. An interrupted new
  // page then cannot be mistaken for an old 100-byte record during recovery.
  ProgramResult intent = Program(
      backend, target, kMigrationIntentOffset, 0xc33c);
  if (intent == kProgramFailed) return kSaveProgramFailure;
  if (intent != kProgramOk) return kSaveVerifyFailure;
  // Program the exact source bytes before the header. All offsets are even.
  for (uint16_t offset = 0; offset < kDataSize; offset += 2) {
    uint16_t value = static_cast<uint16_t>(source[offset]) |
        (static_cast<uint16_t>(source[offset + 1]) << 8);
    ProgramResult result = Program(backend, target, kDataOffset + offset, value);
    if (result == kProgramFailed) return kSaveProgramFailure;
    if (result != kProgramOk) return kSaveVerifyFailure;
  }
  uint8_t header[kHeaderSize];
  EncodeHeader(generation, destination + kDataOffset, header);
  for (uint16_t offset = 0; offset < kHeaderSize; offset += 2) {
    uint16_t value = Read16(header + offset);
    ProgramResult result = Program(backend, target, offset, value);
    if (result == kProgramFailed) return kSaveProgramFailure;
    if (result != kProgramOk) return kSaveVerifyFailure;
  }
  if (!EqualData(source, destination + kDataOffset) ||
      !ValidateContent(destination, kPageSize, 0)) return kSaveCrcFailure;
  if (migration_complete) {
    ProgramResult marked = Program(
        backend, target, kMigrationCompleteOffset, 0xa55a);
    if (marked == kProgramFailed) return kSaveProgramFailure;
    if (marked != kProgramOk) return kSaveVerifyFailure;
  }
  // The only operation that can make this generation visible is last.
  if (Program(backend, target, kCommitOffset, 0xa55a) != kProgramOk) {
    reader->OpenMemory(a, b, kPageSize);
    return kSaveCommitFailure;
  }
  if (!ValidatePage(destination, kPageSize, 0)) {
    reader->OpenMemory(a, b, kPageSize);
    return kSaveCrcFailure;
  }
  if (reader->OpenMemory(a, b, kPageSize) != kOpenReady ||
      reader->selected_bank() != target || reader->generation() != generation) {
    return kSaveReopenFailure;
  }
  return kSaveOk;
}

}  // namespace

void EncodeHeader(uint32_t generation, const uint8_t data[kDataSize],
                  uint8_t header[kHeaderSize]) {
  header[0] = 'B'; header[1] = 'R'; header[2] = 'G'; header[3] = 'L';
  Write16(header + 4, kFormatVersion);
  Write16(header + 6, kDataSize);
  Write32(header + 8, generation);
  Write32(header + 12, 0);
  Write32(header + 16, 0);
  Write32(header + 20, ContentCrc(header, data));
}

bool ValidateContent(const uint8_t* page, uint16_t length,
                     uint32_t* generation) {
  if (!page || length < kPageSize || page[0] != 'B' || page[1] != 'R' ||
      page[2] != 'G' || page[3] != 'L' ||
      Read16(page + 4) != kFormatVersion || Read16(page + 6) != kDataSize ||
      Read32(page + 12) != 0 || Read32(page + 16) != 0 ||
      Read32(page + 20) != ContentCrc(page, page + kDataOffset)) return false;
  if (generation) *generation = Read32(page + 8);
  return true;
}

bool ValidatePage(const uint8_t* page, uint16_t length,
                  uint32_t* generation) {
  return page && length >= kPageSize &&
      page[kCommitOffset] == 0x5a && page[kCommitOffset + 1] == 0xa5 &&
      ValidateContent(page, length, generation);
}

bool HasMigrationCompleteMarker(const uint8_t* page, uint16_t length) {
  return page && length >= kPageSize &&
      Read16(page + kMigrationCompleteOffset) == 0xa55a;
}

uint8_t* SimulatedBackend::MutablePage(Bank bank) const {
  if (!storage_region_) return 0;
  if (bank == kBankA) return storage_region_;
  if (bank == kBankB) return storage_region_ + 2048;
  return 0;
}

const uint8_t* SimulatedBackend::PageView(Bank bank) const {
  return MutablePage(bank);
}

bool SimulatedBackend::ErasePage(Bank bank) {
  uint8_t* page = MutablePage(bank);
  if (!page) return false;
  for (uint16_t i = 0; i < kPageSize; ++i) page[i] = 0xff;
  return true;
}

bool SimulatedBackend::ProgramHalfword(Bank bank, uint16_t offset,
                                       uint16_t value) {
  uint8_t* page = MutablePage(bank);
  if (!page || (offset & 1) || offset > kPageSize - 2) return false;
  uint16_t old = Read16(page + offset);
  // Model one programming operation per erased halfword. Zero is valid data.
  if (old != 0xffff) return false;
  Write16(page + offset, value);
  return true;
}

bool SimulatedBackend::ReadHalfword(Bank bank, uint16_t offset,
                                    uint16_t* value) const {
  const uint8_t* page = MutablePage(bank);
  if (!page || !value || (offset & 1) || offset > kPageSize - 2) return false;
  *value = Read16(page + offset);
  return true;
}

Reader::Reader() : selected_page_(0), generation_(0), selected_bank_(kNoBank) { }

OpenResult Reader::OpenMemory(const uint8_t* bank_a, const uint8_t* bank_b,
                              uint16_t page_size) {
  selected_page_ = 0;
  selected_bank_ = kNoBank;
  generation_ = 0;
  uint32_t gen_a = 0, gen_b = 0;
  bool a = ValidatePage(bank_a, page_size, &gen_a);
  bool b = ValidatePage(bank_b, page_size, &gen_b);
  if (!a && !b) return kOpenNoValidBank;
  if (a && b) {
    uint32_t difference = gen_a - gen_b;
    if (difference == 0) {
      if (!EqualData(bank_a + kDataOffset, bank_b + kDataOffset))
        return kOpenConflict;
    } else if (difference == 0x80000000UL) {
      return kOpenConflict;
    } else if (difference < 0x80000000UL) {
      b = false;
    } else {
      a = false;
    }
  }
  selected_bank_ = a ? kBankA : kBankB;
  selected_page_ = a ? bank_a : bank_b;
  generation_ = a ? gen_a : gen_b;
  return kOpenReady;
}

OpenResult Reader::OpenBackend(const PageBackend& backend) {
  return OpenMemory(backend.PageView(kBankA), backend.PageView(kBankB), kPageSize);
}

bool FirstBankForLegacy(uint8_t legacy_index, Bank* bank) {
  if (!bank || legacy_index >= kLegacyRecordCount) return false;
  uint16_t start = static_cast<uint16_t>(legacy_index) * kLegacyRecordSize;
  uint16_t end = start + kLegacyRecordSize - 1;
  *bank = start > kPageSize - 1 ? kBankA : kBankB;
  if (*bank == kBankB && start <= 3071 && end >= 2048) {
    *bank = kBankA;
  }
  return true;
}

bool ValidateLegacyRecord(const uint8_t region[kStorageSize], uint8_t index) {
  return LegacyValidImpl(region, index);
}

bool MarkMigrationComplete(PageBackend& backend, Bank bank) {
  const uint8_t* page = backend.PageView(bank);
  if (!ValidatePage(page, kPageSize, 0)) return false;
  uint16_t existing = 0;
  if (!backend.ReadHalfword(bank, kMigrationCompleteOffset, &existing))
    return false;
  if (existing == 0xa55a) return true;
  if (existing != 0xffff) return false;
  return Program(backend, bank, kMigrationCompleteOffset, 0xa55a) ==
      kProgramOk;
}

SaveResult PrepareFirst(PageBackend& backend, Reader* reader,
                        const uint8_t legacy_region[kStorageSize],
                        uint8_t legacy_index) {
  if (!reader || !legacy_region || legacy_index >= kLegacyRecordCount)
    return kSaveInvalidArgument;
  if (!ValidateLegacyRecord(legacy_region, legacy_index))
    return kSaveInvalidLegacy;
  const uint8_t* a = backend.PageView(kBankA);
  const uint8_t* b = backend.PageView(kBankB);
  if (a != legacy_region || b != legacy_region + 2048 ||
      !DisjointPages(a, b)) return kSaveInvalidArgument;
  OpenResult status = reader->OpenBackend(backend);
  if (status == kOpenConflict) return kSaveConflict;
  if (status == kOpenReady) return kSaveActiveBankExists;
  Bank target = kNoBank;
  if (!FirstBankForLegacy(legacy_index, &target)) return kSaveInvalidArgument;
  const uint8_t* record = legacy_region +
      static_cast<uint16_t>(legacy_index) * kLegacyRecordSize;
  if (SourceOverlapsPage(record, backend.PageView(target)) ||
      // A full legacy record, including checksum/version, must survive erase.
      (target == kBankA && record < legacy_region + kPageSize &&
       record + kLegacyRecordSize > legacy_region) ||
      (target == kBankB && record < legacy_region + 3072 &&
       record + kLegacyRecordSize > legacy_region + 2048)) {
    return kSaveUnsafeLegacyTarget;
  }
  return WriteNew(backend, reader, target, record, 0, false);
}

SaveResult Save(PageBackend& backend, Reader* reader,
                const uint8_t data[kDataSize]) {
  if (!reader || !data) return kSaveInvalidArgument;
  const uint8_t* a = backend.PageView(kBankA);
  const uint8_t* b = backend.PageView(kBankB);
  if (!DisjointPages(a, b)) return kSaveInvalidArgument;
  OpenResult status = reader->OpenMemory(a, b, kPageSize);
  if (status == kOpenConflict) return kSaveConflict;
  if (status != kOpenReady) return kSaveNoActiveBank;
  const uint8_t* old_data = reader->data();
  for (uint8_t i = 20; i < 40; ++i) {
    if (old_data[i] != data[i]) return kSaveCalibrationChanged;
  }
  Bank target = reader->selected_bank() == kBankA ? kBankB : kBankA;
  bool completed =
      (ValidatePage(a, kPageSize, 0) &&
       HasMigrationCompleteMarker(a, kPageSize)) ||
      (ValidatePage(b, kPageSize, 0) &&
       HasMigrationCompleteMarker(b, kPageSize));
  return WriteNew(backend, reader, target, data, reader->generation() + 1,
                  completed);
}

}  // namespace global_storage
}  // namespace braids
