// Redundant global SettingsData storage. This component has no FLASH register I/O.
#ifndef BRAIDS_GLOBAL_STORAGE_H_
#define BRAIDS_GLOBAL_STORAGE_H_

#include <stdint.h>

namespace braids {
namespace global_storage {

enum {
  kStorageBase = 0x0801f000,
  kBankAAddress = 0x0801f000,
  kBankBAddress = 0x0801f800,
  kStorageSize = 4096,
  kPageSize = 1024,
  kHeaderSize = 24,
  kDataOffset = 24,
  kDataSize = 96,
  kCommitOffset = 120,
  kImageSize = 122,
  kMigrationCompleteOffset = 122,
  kMigrationIntentOffset = 124,
  kFormatVersion = 1,
  kLegacyRecordSize = 100,
  kLegacyRecordCount = 40
};

enum Bank { kNoBank, kBankA, kBankB };
enum OpenResult { kOpenReady, kOpenNoValidBank, kOpenConflict };
enum SaveResult {
  kSaveOk,
  kSaveInvalidArgument,
  kSaveInvalidLegacy,
  kSaveUnsafeLegacyTarget,
  kSaveActiveBankExists,
  kSaveNoActiveBank,
  kSaveConflict,
  kSaveCalibrationChanged,
  kSaveEraseFailure,
  kSaveEraseVerifyFailure,
  kSaveProgramFailure,
  kSaveVerifyFailure,
  kSaveCrcFailure,
  kSaveCommitFailure,  // The marker may have been written; reopen the reader.
  kSaveReopenFailure   // A valid new page may exist; no bank is assumed.
};

// Byte offsets: magic 0..3 (BRGL), version 4..5, data size 6..7,
// generation 8..11, flags 12..15 (zero), reserved 16..19 (zero),
// CRC-32/ISO-HDLC 20..23 over header 0..19 followed by data 24..119,
// exact SettingsData 24..119, commit 120..121 (5A A5).
// The remaining 902 bytes are reserved and excluded from validation.
void EncodeHeader(uint32_t generation, const uint8_t data[kDataSize],
                  uint8_t header[kHeaderSize]);
bool ValidateContent(const uint8_t* page, uint16_t length,
                     uint32_t* generation);
bool ValidatePage(const uint8_t* page, uint16_t length,
                  uint32_t* generation);
// Optional one-way completion marker in the first reserved halfword. The
// original 122-byte page image and its CRC remain unchanged.
bool HasMigrationCompleteMarker(const uint8_t* page, uint16_t length);

class PageBackend {
 public:
  virtual const uint8_t* PageView(Bank bank) const = 0;
  virtual bool ErasePage(Bank bank) = 0;
  virtual bool ProgramHalfword(Bank bank, uint16_t offset,
                               uint16_t value) = 0;
  virtual bool ReadHalfword(Bank bank, uint16_t offset,
                            uint16_t* value) const = 0;
};

// Caller owns a 4096-byte region. Only offsets 0..1023 and 2048..3071
// can be erased or programmed. Snapshot pages stay untouched.
class SimulatedBackend : public PageBackend {
 public:
  explicit SimulatedBackend(uint8_t* storage_region)
      : storage_region_(storage_region) { }
  virtual const uint8_t* PageView(Bank bank) const;
  virtual bool ErasePage(Bank bank);
  virtual bool ProgramHalfword(Bank bank, uint16_t offset,
                               uint16_t value);
  virtual bool ReadHalfword(Bank bank, uint16_t offset,
                            uint16_t* value) const;
 private:
  uint8_t* MutablePage(Bank bank) const;
  uint8_t* storage_region_;
};

class Reader {
 public:
  Reader();
  OpenResult OpenMemory(const uint8_t* bank_a, const uint8_t* bank_b,
                        uint16_t page_size);
  OpenResult OpenBackend(const PageBackend& backend);
  const uint8_t* data() const { return selected_page_ == 0
      ? 0 : selected_page_ + kDataOffset; }
  Bank selected_bank() const { return selected_bank_; }
  uint32_t generation() const { return generation_; }
 private:
  const uint8_t* selected_page_;
  uint32_t generation_;
  Bank selected_bank_;
};

// Select the first global destination without overlapping the indexed
// 100-byte legacy record, including records that cross page boundaries.
bool FirstBankForLegacy(uint8_t legacy_index, Bank* bank);
// Matches the offline preflight's record checksum, version and Settings::Init
// range checks, including a terminated marquee. Selection is a separate step.
bool ValidateLegacyRecord(const uint8_t region[kStorageSize],
                          uint8_t legacy_index);
// Only after both snapshot banks validate. This never erases a global page.
bool MarkMigrationComplete(PageBackend& backend, Bank bank);

// Requires a checksum/version-valid legacy record in the same supplied 4 KiB
// region, no valid global bank, and a backend mapped to F000/F800 offsets.
// The 96 source bytes are copied exactly, without a page-sized RAM buffer.
SaveResult PrepareFirst(PageBackend& backend, Reader* reader,
                        const uint8_t legacy_region[kStorageSize],
                        uint8_t legacy_index);

// Requires one valid bank. Only the inactive bank is erased/programmed.
// Calibration bytes 20..39 must match the active copy exactly.
SaveResult Save(PageBackend& backend, Reader* reader,
                const uint8_t data[kDataSize]);

}  // namespace global_storage
}  // namespace braids

#endif  // BRAIDS_GLOBAL_STORAGE_H_
