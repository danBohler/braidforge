// Read-only selection of redundant snapshot pages.

#ifndef BRAIDS_SNAPSHOT_READER_H_
#define BRAIDS_SNAPSHOT_READER_H_

#include "braids/snapshot_codec.h"

namespace braids {
namespace snapshot_reader {

enum {
  kBankAAddress = 0x0801f400,
  kBankBAddress = 0x0801fc00
};

enum Bank { kNoBank, kBankA, kBankB };
enum OpenResult { kOpenReady, kOpenNoValidBank, kOpenConflict };
enum SlotResult {
  kSlotReady,
  kSlotEmpty,
  kSlotNoBank,
  kSlotInvalidArgument,
  kSlotCorrupt,
  kSlotUnavailableShape
};

class Reader {
 public:
  Reader();

  // The supplied buffers must remain readable while ReadSlot is used.
  // No data is copied and no settings or external memory are changed.
  OpenResult OpenMemory(const uint8_t* bank_a, const uint8_t* bank_b,
                        uint16_t page_size);
  // The only entry point that touches the actual flash addresses.
  OpenResult OpenFlash();

  // The output is changed only when kSlotReady is returned.
  SlotResult ReadSlot(uint8_t slot, snapshot_codec::Snapshot* output) const;
  Bank selected_bank() const { return selected_bank_; }
  uint32_t generation() const { return generation_; }

 private:
  const uint8_t* selected_page_;
  uint32_t generation_;
  Bank selected_bank_;
};

}  // namespace snapshot_reader
}  // namespace braids

#endif  // BRAIDS_SNAPSHOT_READER_H_
