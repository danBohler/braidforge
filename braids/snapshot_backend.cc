#include "braids/snapshot_backend.h"

namespace braids {
namespace snapshot_backend {

uint8_t* SimulatedPageBackend::MutablePage(snapshot_reader::Bank bank) const {
  if (bank == snapshot_reader::kBankA) return bank_a_;
  if (bank == snapshot_reader::kBankB) return bank_b_;
  return 0;
}

const uint8_t* SimulatedPageBackend::PageView(
    snapshot_reader::Bank bank) const {
  return MutablePage(bank);
}

bool SimulatedPageBackend::ErasePage(snapshot_reader::Bank bank) {
  uint8_t* page = MutablePage(bank);
  if (page == 0) return false;
  for (uint16_t i = 0; i < snapshot_codec::kFlashPageSize; ++i) {
    page[i] = 0xff;
  }
  return true;
}

bool SimulatedPageBackend::ProgramHalfword(snapshot_reader::Bank bank,
                                            uint16_t offset, uint16_t value) {
  uint8_t* page = MutablePage(bank);
  if (page == 0 || (offset & 1) ||
      offset > snapshot_codec::kFlashPageSize - 2) return false;
  uint16_t old_value = static_cast<uint16_t>(page[offset]) |
                       (static_cast<uint16_t>(page[offset + 1]) << 8);
  // STM32F103 FPEC rejects programming a non-erased halfword, except that
  // programming 0x0000 is allowed. This also rejects every 0-to-1 attempt.
  if (old_value != 0xffff && value != 0x0000) return false;
  page[offset] = static_cast<uint8_t>(value);
  page[offset + 1] = static_cast<uint8_t>(value >> 8);
  return true;
}

bool SimulatedPageBackend::ReadHalfword(snapshot_reader::Bank bank,
                                         uint16_t offset,
                                         uint16_t* value) const {
  const uint8_t* page = MutablePage(bank);
  if (page == 0 || value == 0 || (offset & 1) ||
      offset > snapshot_codec::kFlashPageSize - 2) return false;
  *value = static_cast<uint16_t>(page[offset]) |
           (static_cast<uint16_t>(page[offset + 1]) << 8);
  return true;
}

}  // namespace snapshot_backend
}  // namespace braids
