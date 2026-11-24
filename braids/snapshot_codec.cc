#include "braids/snapshot_codec.h"

#include "braids/settings.h"

namespace braids {
namespace snapshot_codec {

typedef char ShapeRangeMatchesSettings[
    (kMaxShape == static_cast<int>(MACRO_OSC_SHAPE_BASIMILUS))
        ? 1 : -1];
typedef char PageFitsFlash[(kPageImageSize <= kFlashPageSize) ? 1 : -1];

namespace {

const char kAlphabet[] =
    " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_";
const uint8_t kMagic[4] = { 'B', 'R', 'S', 'P' };
typedef char AlphabetHas64Symbols[(sizeof(kAlphabet) == 65) ? 1 : -1];

uint16_t Read16(const uint8_t* p) {
  return static_cast<uint16_t>(p[0]) |
      (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t Read32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) |
      (static_cast<uint32_t>(p[1]) << 8) |
      (static_cast<uint32_t>(p[2]) << 16) |
      (static_cast<uint32_t>(p[3]) << 24);
}

void Write16(uint8_t* p, uint16_t value) {
  p[0] = static_cast<uint8_t>(value);
  p[1] = static_cast<uint8_t>(value >> 8);
}

void Write32(uint8_t* p, uint32_t value) {
  p[0] = static_cast<uint8_t>(value);
  p[1] = static_cast<uint8_t>(value >> 8);
  p[2] = static_cast<uint8_t>(value >> 16);
  p[3] = static_cast<uint8_t>(value >> 24);
}

uint16_t RecordCrc(uint8_t slot, const uint8_t* data) {
  uint16_t crc = Crc16CcittFalse(&slot, 1);
  // Continue the same CRC rather than allocating a 14-byte temporary buffer.
  for (uint8_t i = 0; i < 13; ++i) {
    crc ^= static_cast<uint16_t>(data[i]) << 8;
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
    }
  }
  return crc;
}

}  // namespace

char NameCharacter(uint8_t symbol) {
  return symbol < 64 ? kAlphabet[symbol] : '\0';
}

int8_t NameSymbol(char c) {
  for (uint8_t i = 0; i < 64; ++i) {
    if (kAlphabet[i] == c) return i;
  }
  return -1;
}

uint16_t Crc16CcittFalse(const uint8_t* data, uint16_t length) {
  uint16_t crc = 0xffff;
  for (uint16_t i = 0; i < length; ++i) {
    crc ^= static_cast<uint16_t>(data[i]) << 8;
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
    }
  }
  return crc;
}

uint32_t Crc32IsoHdlcUpdate(uint32_t state, uint8_t byte) {
  state ^= byte;
  for (uint8_t bit = 0; bit < 8; ++bit) {
    state = (state & 1) ? (state >> 1) ^ 0xedb88320UL : state >> 1;
  }
  return state;
}

uint32_t Crc32IsoHdlc(const uint8_t* data, uint16_t length) {
  uint32_t crc = 0xffffffffUL;
  for (uint16_t i = 0; i < length; ++i) {
    crc = Crc32IsoHdlcUpdate(crc, data[i]);
  }
  return crc ^ 0xffffffffUL;
}

void EncodeEmptyRecord(uint8_t out[kRecordSize]) {
  for (uint8_t i = 0; i < kRecordSize; ++i) out[i] = 0xff;
}

Result EncodeRecord(uint8_t slot, const Snapshot& snapshot,
                    uint8_t out[kRecordSize]) {
  if (slot >= kSlotCount) return kInvalidSlot;
  if (snapshot.shape > kMaxShape) return kInvalidShape;
  if (snapshot.timbre > 32767 || snapshot.color > 32767) return kInvalidValue;

  uint8_t symbols[kNameLength];
  bool ended = false;
  for (uint8_t i = 0; i < kNameLength; ++i) {
    char c = snapshot.name[i];
    if (c == '\0') ended = true;
    int8_t symbol = NameSymbol(ended ? ' ' : c);
    if (symbol < 0) return kInvalidName;
    symbols[i] = static_cast<uint8_t>(symbol);
  }
  if (!ended && snapshot.name[kNameLength] != '\0') return kInvalidName;

  out[0] = snapshot.shape;  // Bits 6 and 7 clear.
  Write16(out + 1, snapshot.timbre);
  Write16(out + 3, snapshot.color);
  for (uint8_t i = 5; i <= 12; ++i) out[i] = 0;
  for (uint8_t i = 0; i < kNameLength; ++i) {
    uint8_t bit_offset = i * 6;
    uint8_t byte_offset = bit_offset >> 3;
    uint8_t shift = bit_offset & 7;
    uint16_t packed = static_cast<uint16_t>(symbols[i]) << shift;
    out[5 + byte_offset] |= static_cast<uint8_t>(packed);
    if (shift > 2) out[6 + byte_offset] |= static_cast<uint8_t>(packed >> 8);
  }
  Write16(out + 13, RecordCrc(slot, out));
  return kOk;
}

Result DecodeRecord(uint8_t slot, const uint8_t in[kRecordSize],
                    Snapshot* snapshot) {
  if (slot >= kSlotCount) return kInvalidSlot;
  if (snapshot == 0) return kInvalidValue;
  if (in[0] & 0x80) {
    for (uint8_t i = 0; i < kRecordSize; ++i) {
      if (in[i] != 0xff) return kInvalidRecord;
    }
    return kEmpty;
  }
  if (in[0] & 0x40) return kReservedBits;
  if ((in[12] & 0xf0) != 0) return kInvalidPadding;
  if (Read16(in + 13) != RecordCrc(slot, in)) return kInvalidCrc;
  if ((in[0] & 0x3f) > kMaxShape) return kInvalidShape;
  uint16_t timbre = Read16(in + 1);
  uint16_t color = Read16(in + 3);
  if (timbre > 32767 || color > 32767) return kInvalidValue;

  char name[kNameLength + 1];
  for (uint8_t i = 0; i < kNameLength; ++i) {
    uint8_t bit_offset = i * 6;
    uint8_t byte_offset = bit_offset >> 3;
    uint8_t shift = bit_offset & 7;
    uint16_t packed = in[5 + byte_offset];
    if (shift > 2) packed |= static_cast<uint16_t>(in[6 + byte_offset]) << 8;
    name[i] = kAlphabet[(packed >> shift) & 0x3f];
  }
  name[kNameLength] = '\0';
  // The binary representation is always ten symbols; the API trims padding.
  for (int8_t i = kNameLength - 1; i >= 0 && name[i] == ' '; --i) {
    name[i] = '\0';
  }
  snapshot->shape = in[0] & 0x3f;
  snapshot->timbre = timbre;
  snapshot->color = color;
  for (uint8_t i = 0; i <= kNameLength; ++i) snapshot->name[i] = name[i];
  return kOk;
}

void EncodePageHeader(uint32_t generation,
                      const uint8_t payload[kPayloadSize],
                      uint8_t out[kHeaderSize]) {
  for (uint8_t i = 0; i < 4; ++i) out[i] = kMagic[i];
  Write16(out + 4, kFormatVersion);
  Write16(out + 6, kPayloadSize);
  Write32(out + 8, generation);
  Write32(out + 12, Crc32IsoHdlc(payload, kPayloadSize));
  out[16] = kSlotCount;
  out[17] = 0;  // Flags.
  out[18] = 0;  // Reserved.
  out[19] = 0;
  Write32(out + 20, Crc32IsoHdlc(out, 20));
}

Result ValidatePageContent(const uint8_t* page, uint16_t length,
                           uint32_t* generation, uint8_t* bad_slot) {
  if (page == 0 || length < kFlashPageSize) return kInvalidHeader;
  for (uint8_t i = 0; i < 4; ++i) {
    if (page[i] != kMagic[i]) return kInvalidHeader;
  }
  if (Read16(page + 4) != kFormatVersion ||
      Read16(page + 6) != kPayloadSize ||
      page[16] != kSlotCount || page[17] != 0 ||
      Read16(page + 18) != 0 ||
      Read32(page + 20) != Crc32IsoHdlc(page, 20)) {
    return kInvalidHeader;
  }
  if (Read32(page + 12) != Crc32IsoHdlc(page + kPayloadOffset, kPayloadSize)) {
    return kInvalidPayload;
  }
  Snapshot scratch;
  for (uint8_t slot = 0; slot < kSlotCount; ++slot) {
    Result result = DecodeRecord(slot,
                                 page + kPayloadOffset + slot * kRecordSize,
                                 &scratch);
    if (result != kOk && result != kEmpty) {
      if (bad_slot != 0) *bad_slot = slot;
      return kInvalidRecord;
    }
  }
  if (generation != 0) *generation = Read32(page + 8);
  return kOk;
}

Result ValidatePage(const uint8_t* page, uint16_t length,
                    uint32_t* generation, uint8_t* bad_slot) {
  if (page == 0 || length < kFlashPageSize) return kInvalidHeader;
  if (page[kCommitOffset] != 0x5a || page[kCommitOffset + 1] != 0xa5) {
    return kInvalidCommit;
  }
  return ValidatePageContent(page, length, generation, bad_slot);
}

}  // namespace snapshot_codec
}  // namespace braids
