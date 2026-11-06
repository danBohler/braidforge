// Snapshot wire format. All offsets refer to bytes, never to C++ object layout.

#ifndef BRAIDS_SNAPSHOT_CODEC_H_
#define BRAIDS_SNAPSHOT_CODEC_H_

#include <stdint.h>

namespace braids {
namespace snapshot_codec {

enum {
  kSlotCount = 64,
  kRecordSize = 15,
  kNameLength = 10,
  kHeaderSize = 24,
  kPayloadOffset = kHeaderSize,
  kPayloadSize = kSlotCount * kRecordSize,
  kCommitOffset = kPayloadOffset + kPayloadSize,
  kPageImageSize = kCommitOffset + 2,
  kFlashPageSize = 1024,
  kFormatVersion = 1,
  kMaxShape = 51
};

// Bit 7 is the flash-friendly validity bit: zero = valid, one = empty.
// An empty record is exactly 15 erased bytes (0xff); it has no record CRC.
// All valid records have bit 6 clear and a CRC covering slot index and bytes 0..12.
struct Snapshot {
  uint8_t shape;
  uint16_t timbre;
  uint16_t color;
  char name[kNameLength + 1];  // NUL-terminated; trailing spaces are canonicalized.
};

enum Result {
  kOk,
  kEmpty,
  kInvalidSlot,
  kInvalidShape,
  kInvalidValue,
  kInvalidName,
  kInvalidPadding,
  kReservedBits,
  kInvalidCrc,
  kInvalidHeader,
  kInvalidPayload,
  kInvalidCommit,
  kInvalidRecord
};

// Output buffers are caller-owned. Inputs and outputs must not overlap.
Result EncodeRecord(uint8_t slot, const Snapshot& snapshot,
                    uint8_t out[kRecordSize]);
Result DecodeRecord(uint8_t slot, const uint8_t in[kRecordSize],
                    Snapshot* snapshot);
void EncodeEmptyRecord(uint8_t out[kRecordSize]);
// The editor and codec share one exact 64-symbol alphabet.
char NameCharacter(uint8_t symbol);
int8_t NameSymbol(char character);

uint16_t Crc16CcittFalse(const uint8_t* data, uint16_t length);
// Incremental CRC-32 state: initialize to 0xffffffff, finish with xor 0xffffffff.
uint32_t Crc32IsoHdlcUpdate(uint32_t state, uint8_t byte);
uint32_t Crc32IsoHdlc(const uint8_t* data, uint16_t length);

// Header: magic[4], version u16, payload size u16, generation u32,
// payload CRC-32 u32, slot count u8, flags u8, reserved u16,
// header CRC-32 u32 over bytes 0..19. All integers are little endian.
// A committed page has bytes 0x5a, 0xa5 at kCommitOffset.
void EncodePageHeader(uint32_t generation,
                      const uint8_t payload[kPayloadSize],
                      uint8_t out[kHeaderSize]);
// Validate all written content before the final commit halfword is programmed.
Result ValidatePageContent(const uint8_t* page, uint16_t length,
                           uint32_t* generation, uint8_t* bad_slot);
// The page must point to at least kFlashPageSize accessible bytes. This
// function only reads the supplied memory; it performs no physical flash I/O.
// generation is set only for a valid page; bad_slot only for kInvalidRecord.
Result ValidatePage(const uint8_t* page, uint16_t length,
                    uint32_t* generation, uint8_t* bad_slot);

}  // namespace snapshot_codec
}  // namespace braids

#endif  // BRAIDS_SNAPSHOT_CODEC_H_
