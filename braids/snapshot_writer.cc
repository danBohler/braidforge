#include "braids/snapshot_writer.h"

#include "braids/settings.h"

namespace braids {
namespace snapshot_writer {

namespace {

enum ProgramResult { kProgramOk, kProgramFailed, kReadbackFailed };

ProgramResult ProgramVerified(snapshot_backend::PageBackend& backend,
                              snapshot_reader::Bank bank, uint16_t offset,
                              uint16_t value) {
  if (!backend.ProgramHalfword(bank, offset, value)) return kProgramFailed;
  uint16_t readback = 0;
  if (!backend.ReadHalfword(bank, offset, &readback) || readback != value) {
    return kReadbackFailed;
  }
  return kProgramOk;
}

uint8_t SourceByte(const uint8_t* old_page, const uint8_t* replacement,
                   uint16_t slot_offset, uint16_t payload_offset) {
  if (payload_offset >= slot_offset &&
      payload_offset < slot_offset + snapshot_codec::kRecordSize) {
    return replacement[payload_offset - slot_offset];
  }
  return old_page ? old_page[snapshot_codec::kPayloadOffset + payload_offset]
                  : 0xff;
}

}  // namespace

SaveResult SaveSlot(snapshot_backend::PageBackend& backend,
                    snapshot_reader::Reader* reader, uint8_t slot,
                    const snapshot_codec::Snapshot& snapshot) {
  if (reader == 0 || slot >= snapshot_codec::kSlotCount) {
    return kSaveInvalidArgument;
  }
  if (!IsShapePlayable(snapshot.shape)) return kSaveInvalidSnapshot;
  uint8_t replacement[snapshot_codec::kRecordSize];
  if (snapshot_codec::EncodeRecord(slot, snapshot, replacement) !=
      snapshot_codec::kOk) return kSaveInvalidSnapshot;

  const uint8_t* bank_a = backend.PageView(snapshot_reader::kBankA);
  const uint8_t* bank_b = backend.PageView(snapshot_reader::kBankB);
  // An aliased backend could erase the only valid copy while targeting B.
  uintptr_t address_a = reinterpret_cast<uintptr_t>(bank_a);
  uintptr_t address_b = reinterpret_cast<uintptr_t>(bank_b);
  if (address_a == 0 || address_b == 0 ||
      (address_a < address_b ? address_b - address_a : address_a - address_b)
          < snapshot_codec::kFlashPageSize) {
    return kSaveInvalidArgument;
  }
  snapshot_reader::OpenResult opened = reader->OpenMemory(
      bank_a, bank_b, snapshot_codec::kFlashPageSize);
  if (opened == snapshot_reader::kOpenConflict) return kSaveConflict;
  if (opened != snapshot_reader::kOpenReady) return kSaveNoActiveBank;

  snapshot_reader::Bank old_bank = reader->selected_bank();
  snapshot_reader::Bank new_bank = old_bank == snapshot_reader::kBankA
      ? snapshot_reader::kBankB : snapshot_reader::kBankA;
  const uint8_t* old_page = old_bank == snapshot_reader::kNoBank
      ? 0 : backend.PageView(old_bank);
  if ((old_bank != snapshot_reader::kNoBank && old_page == 0) ||
      backend.PageView(new_bank) == 0) {
    return kSaveInvalidArgument;
  }
  uint32_t new_generation = reader->generation() + 1;
  if (!backend.ErasePage(new_bank)) return kSaveEraseFailure;
  for (uint16_t offset = 0; offset < snapshot_codec::kFlashPageSize;
       offset += 2) {
    uint16_t erased = 0;
    if (!backend.ReadHalfword(new_bank, offset, &erased) || erased != 0xffff) {
      return kSaveVerifyFailure;
    }
  }

  uint32_t expected_crc = 0xffffffffUL;
  const uint16_t slot_offset = static_cast<uint16_t>(slot) *
                               snapshot_codec::kRecordSize;
  for (uint16_t i = 0; i < snapshot_codec::kPayloadSize; i += 2) {
    uint8_t low = SourceByte(old_page, replacement, slot_offset, i);
    uint8_t high = SourceByte(old_page, replacement, slot_offset, i + 1);
    expected_crc = snapshot_codec::Crc32IsoHdlcUpdate(expected_crc, low);
    expected_crc = snapshot_codec::Crc32IsoHdlcUpdate(expected_crc, high);
    uint16_t value = static_cast<uint16_t>(low) |
                     (static_cast<uint16_t>(high) << 8);
    ProgramResult written = ProgramVerified(
        backend, new_bank, snapshot_codec::kPayloadOffset + i, value);
    if (written == kProgramFailed) return kSaveProgramFailure;
    if (written != kProgramOk) return kSaveVerifyFailure;
  }
  expected_crc ^= 0xffffffffUL;
  const uint8_t* new_page = backend.PageView(new_bank);
  if (snapshot_codec::Crc32IsoHdlc(
          new_page + snapshot_codec::kPayloadOffset,
          snapshot_codec::kPayloadSize) != expected_crc) {
    return kSaveCrcFailure;
  }

  uint8_t header[snapshot_codec::kHeaderSize];
  snapshot_codec::EncodePageHeader(
      new_generation, new_page + snapshot_codec::kPayloadOffset, header);
  for (uint16_t offset = 0; offset < snapshot_codec::kHeaderSize;
       offset += 2) {
    uint16_t value = static_cast<uint16_t>(header[offset]) |
                     (static_cast<uint16_t>(header[offset + 1]) << 8);
    ProgramResult written = ProgramVerified(backend, new_bank, offset, value);
    if (written == kProgramFailed) return kSaveProgramFailure;
    if (written != kProgramOk) return kSaveVerifyFailure;
  }
  if (snapshot_codec::ValidatePageContent(
          new_page, snapshot_codec::kFlashPageSize, 0, 0) !=
      snapshot_codec::kOk) return kSaveCrcFailure;

  // Last programmed halfword: an uncommitted page cannot supersede the old one.
  if (ProgramVerified(backend, new_bank, snapshot_codec::kCommitOffset,
                      0xa55a) != kProgramOk) {
    // A failed physical operation may still have FLASH_BSY set. Do not read
    // either page here. The caller must report uncertainty and stop writing;
    // a later diagnostic can reopen both banks after the controller is idle.
    return kSaveCommitFailure;
  }
  if (snapshot_codec::ValidatePage(
          new_page, snapshot_codec::kFlashPageSize, 0, 0) !=
      snapshot_codec::kOk) {
    // Confirmation reached flash, so even a failed validation is uncertain.
    return kSavePostCommitFailure;
  }
  if (reader->OpenMemory(bank_a, bank_b, snapshot_codec::kFlashPageSize) !=
          snapshot_reader::kOpenReady ||
      reader->selected_bank() != new_bank ||
      reader->generation() != new_generation) {
    return kSaveReopenFailure;
  }
  return kSaveOk;
}

}  // namespace snapshot_writer
}  // namespace braids
