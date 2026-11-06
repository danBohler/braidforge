// Transaction backend interface and RAM-only STM32F103 page simulator.

#ifndef BRAIDS_SNAPSHOT_BACKEND_H_
#define BRAIDS_SNAPSHOT_BACKEND_H_

#include "braids/snapshot_reader.h"

namespace braids {
namespace snapshot_backend {

class PageBackend {
 public:
  // PageView must remain stable for the duration of SaveSlot. Physical flash
  // backends may return the memory-mapped, read-only page address.
  virtual const uint8_t* PageView(snapshot_reader::Bank bank) const = 0;
  virtual bool ErasePage(snapshot_reader::Bank bank) = 0;
  virtual bool ProgramHalfword(snapshot_reader::Bank bank, uint16_t offset,
                               uint16_t value) = 0;
  virtual bool ReadHalfword(snapshot_reader::Bank bank, uint16_t offset,
                            uint16_t* value) const = 0;
};

// The caller owns both 1024-byte arrays. This class owns no page buffer.
class SimulatedPageBackend : public PageBackend {
 public:
  SimulatedPageBackend(uint8_t* bank_a, uint8_t* bank_b)
      : bank_a_(bank_a), bank_b_(bank_b) { }
  virtual const uint8_t* PageView(snapshot_reader::Bank bank) const;
  virtual bool ErasePage(snapshot_reader::Bank bank);
  virtual bool ProgramHalfword(snapshot_reader::Bank bank, uint16_t offset,
                               uint16_t value);
  virtual bool ReadHalfword(snapshot_reader::Bank bank, uint16_t offset,
                            uint16_t* value) const;

 private:
  uint8_t* MutablePage(snapshot_reader::Bank bank) const;
  uint8_t* bank_a_;
  uint8_t* bank_b_;
};

}  // namespace snapshot_backend
}  // namespace braids

#endif  // BRAIDS_SNAPSHOT_BACKEND_H_
