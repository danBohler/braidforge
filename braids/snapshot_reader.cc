#include "braids/snapshot_reader.h"

#include "braids/settings.h"

namespace braids {
namespace snapshot_reader {

namespace {

bool PayloadsMatch(const uint8_t* a, const uint8_t* b) {
  for (uint16_t i = 0; i < snapshot_codec::kPayloadSize; ++i) {
    if (a[snapshot_codec::kPayloadOffset + i] !=
        b[snapshot_codec::kPayloadOffset + i]) {
      return false;
    }
  }
  return true;
}

}  // namespace

Reader::Reader() : selected_page_(0), generation_(0), selected_bank_(kNoBank) { }

OpenResult Reader::OpenMemory(const uint8_t* bank_a, const uint8_t* bank_b,
                              uint16_t page_size) {
  // Invalidate the previous selection before inspecting either candidate.
  selected_page_ = 0;
  generation_ = 0;
  selected_bank_ = kNoBank;

  uint32_t generation_a = 0;
  uint32_t generation_b = 0;
  bool valid_a = snapshot_codec::ValidatePage(
      bank_a, page_size, &generation_a, 0) == snapshot_codec::kOk;
  bool valid_b = snapshot_codec::ValidatePage(
      bank_b, page_size, &generation_b, 0) == snapshot_codec::kOk;
  if (!valid_a && !valid_b) {
    // Two fully erased banks represent 64 empty slots. Do not repair or
    // initialize flash on boot, and never disguise damaged data as empty.
    if (!bank_a || !bank_b || page_size != snapshot_codec::kFlashPageSize)
      return kOpenNoValidBank;
    for (uint16_t i = 0; i < page_size; ++i) {
      if (bank_a[i] != 0xff || bank_b[i] != 0xff) return kOpenNoValidBank;
    }
    selected_page_ = bank_a;
    return kOpenReady;  // kNoBank: virtual, erased storage until explicit SAVE.
  }

  if (valid_a && valid_b) {
    uint32_t distance = generation_a - generation_b;
    if (distance == 0) {
      // Equal generations are safe to select only if the payloads agree.
      if (!PayloadsMatch(bank_a, bank_b)) return kOpenConflict;
    } else if (distance == 0x80000000UL) {
      // The serial-number order is undefined exactly half a cycle apart.
      return kOpenConflict;
    } else if (distance < 0x80000000UL) {
      valid_b = false;
    } else {
      valid_a = false;
    }
  }

  // Equal, identical generations choose A deterministically.
  selected_bank_ = valid_a ? kBankA : kBankB;
  selected_page_ = valid_a ? bank_a : bank_b;
  generation_ = valid_a ? generation_a : generation_b;
  return kOpenReady;
}

OpenResult Reader::OpenFlash() {
  return OpenMemory(reinterpret_cast<const uint8_t*>(kBankAAddress),
                    reinterpret_cast<const uint8_t*>(kBankBAddress),
                    snapshot_codec::kFlashPageSize);
}

SlotResult Reader::ReadSlot(uint8_t slot,
                            snapshot_codec::Snapshot* output) const {
  if (slot >= snapshot_codec::kSlotCount || output == 0) {
    return kSlotInvalidArgument;
  }
  if (selected_page_ == 0) return kSlotNoBank;
  if (selected_bank_ == kNoBank) return kSlotEmpty;
  const uint8_t* record = selected_page_ + snapshot_codec::kPayloadOffset +
                          static_cast<uint16_t>(slot) * snapshot_codec::kRecordSize;
  snapshot_codec::Result result = snapshot_codec::DecodeRecord(
      slot, record, output);
  if (result == snapshot_codec::kOk) {
    return IsShapePlayable(output->shape)
        ? kSlotReady : kSlotUnavailableShape;
  }
  if (result == snapshot_codec::kEmpty) return kSlotEmpty;
  return kSlotCorrupt;
}

}  // namespace snapshot_reader
}  // namespace braids
