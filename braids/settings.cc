// Copyright 2012 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
// 
// See http://creativecommons.org/licenses/MIT/ for more information.
//
// -----------------------------------------------------------------------------
//
// Settings

#include "braids/settings.h"

#include <cstring>

#include "braids/global_storage.h"
#include "braids/snapshot_codec.h"
#include "braids/snapshot_reader.h"

namespace braids {

typedef char SettingsDataMustBe96Bytes[(sizeof(SettingsData) == 96) ? 1 : -1];
typedef char CalibrationMustStartAt20[
    (offsetof(SettingsData, pitch_cv_offset) == 20) ? 1 : -1];
typedef char CalibrationMustEndAt40[
    (offsetof(SettingsData, marquee_text) == 40) ? 1 : -1];

namespace {

uint16_t Read16(const uint8_t* p) {
  return static_cast<uint16_t>(p[0]) |
      (static_cast<uint16_t>(p[1]) << 8);
}

bool Erased(const uint8_t* p, uint16_t length) {
  for (uint16_t i = 0; i < length; ++i) {
    if (p[i] != 0xff) return false;
  }
  return true;
}

bool LegacyChecksumAndVersion(const uint8_t* p, uint8_t index) {
  uint16_t sum = 0;
  for (uint8_t i = 0; i < global_storage::kDataSize; ++i) sum += p[i];
  return Read16(p + 96) == sum && Read16(p + 98) == index;
}

bool NewFootprint(const uint8_t* region) {
  const uint8_t* a = region;
  const uint8_t* b = region + 2048;
  const uint8_t* sa = region + 1024;
  const uint8_t* sb = region + 3072;
  const uint8_t* globals[2] = { a, b };
  const uint8_t* snapshots[2] = { sa, sb };
  for (uint8_t i = 0; i < 2; ++i) {
    const uint8_t* g = globals[i];
    if ((g[0] == 'B' && g[1] == 'R' && g[2] == 'G' && g[3] == 'L') ||
        Read16(g + global_storage::kMigrationIntentOffset) == 0xc33c ||
        Read16(g + global_storage::kMigrationCompleteOffset) == 0xa55a ||
        Read16(g + global_storage::kCommitOffset) == 0xa55a) return true;
    const uint8_t* s = snapshots[i];
    if ((s[0] == 'B' && s[1] == 'R' && s[2] == 'S' && s[3] == 'P') ||
        Read16(s + snapshot_codec::kCommitOffset) == 0xa55a) return true;
  }
  return false;
}

}  // namespace

const SettingsData kInitSettings = {
  MACRO_OSC_SHAPE_CSAW,
  
  RESOLUTION_16_BIT,
  SAMPLE_RATE_96K,
  
  0,  // AD->timbre
  false,  // Trig source
  1,  // Trig delay
  false,  // Meta modulation
  
  PITCH_RANGE_EXTERNAL,
  2,
  0,  // Quantizer is off
  false,
  false,
  false,
  
  2,  // Brightness
  0,  // AD attack
  5,  // AD decay
  0,  // AD->FM
  0,  // AD->COLOR
  0,  // AD->VCA
  0,  // Quantizer root
  
  50,
  15401,
  2048,
  
  { 0, 0 },
  { 32768, 32768 },
  "GREETINGS FROM MUTABLE INSTRUMENTS *EDIT ME*",
};

Settings::StorageStatus Settings::Init() {
  return InitFromMemory(
      reinterpret_cast<const uint8_t*>(global_storage::kStorageBase),
      global_storage::kStorageSize);
}

bool Settings::ValidateData(const uint8_t* bytes) {
  if (!bytes || bytes[95] != 'M') return false;
  for (int32_t i = 0; i <= SETTING_LAST_EDITABLE_SETTING; ++i) {
    const Setting setting = static_cast<Setting>(i);
    const SettingMetadata& setting_metadata = metadata(setting);
    if (bytes[i] < setting_metadata.min_value ||
        bytes[i] > setting_metadata.max_value) return false;
  }
  for (uint8_t i = 0; i < 2; ++i) {
    int16_t offset = static_cast<int16_t>(Read16(bytes + 32 + i * 2));
    if (offset <= -8000 || offset >= 8000 ||
        Read16(bytes + 36 + i * 2) <= 16384) return false;
  }
  for (uint8_t i = 40; i < 95; ++i) {
    if (bytes[i] == 0) return true;
  }
  return false;
}

Settings::StorageStatus Settings::InitFromMemory(const uint8_t* region,
                                                 uint16_t length) {
  loaded_ = false;
  paques_ = false;
  status_ = kStorageReadFailure;
  if (!region || length != global_storage::kStorageSize) return status_;

  const uint8_t* ga = region;
  const uint8_t* gb = region + 2048;
  const uint8_t* sa = region + 1024;
  const uint8_t* sb = region + 3072;
  bool valid_ga = global_storage::ValidatePage(ga, 1024, 0);
  bool valid_gb = global_storage::ValidatePage(gb, 1024, 0);
  bool valid_sa = snapshot_codec::ValidatePage(sa, 1024, 0, 0) ==
      snapshot_codec::kOk;
  bool valid_sb = snapshot_codec::ValidatePage(sb, 1024, 0, 0) ==
      snapshot_codec::kOk;

  global_storage::Reader global_reader;
  snapshot_reader::Reader snapshot_reader;
  if (global_reader.OpenMemory(ga, gb, 1024) == global_storage::kOpenConflict ||
      snapshot_reader.OpenMemory(sa, sb, 1024) ==
          snapshot_reader::kOpenConflict) {
    status_ = kStorageConflict;
    return status_;
  }

  if (valid_ga || valid_gb) {
    const uint8_t* source = global_reader.data();
    if (!ValidateData(source)) {
      status_ = kStorageCorrupt;
      return status_;
    }
    uint16_t marker_a = Read16(ga + global_storage::kMigrationCompleteOffset);
    uint16_t marker_b = Read16(gb + global_storage::kMigrationCompleteOffset);
    if ((valid_ga && marker_a != 0xffff && marker_a != 0xa55a) ||
        (valid_gb && marker_b != 0xffff && marker_b != 0xa55a)) {
      status_ = kStorageConflict;
      return status_;
    }
    bool completed =
        (valid_ga && marker_a == 0xa55a) ||
        (valid_gb && marker_b == 0xa55a);
    status_ = completed
        ? (valid_ga && valid_gb &&
            (valid_sa || Erased(sa, 1024)) && (valid_sb || Erased(sb, 1024))
            ? kStorageNewReady : kStorageNewDegraded)
        : kStorageMigrationIncomplete;
    memcpy(&data_, source, sizeof(data_));
    loaded_ = true;
    CheckPaques();
    return status_;
  }

  // A failed or interrupted new-format write takes precedence over stale
  // legacy records. There is no automatic migration or repair on boot.
  if (valid_sa || valid_sb || NewFootprint(region)) {
    status_ = kStorageMigrationIncomplete;
    return status_;
  }

  int16_t last = -1;
  for (uint8_t i = 0; i < global_storage::kLegacyRecordCount; ++i) {
    if (LegacyChecksumAndVersion(region + static_cast<uint16_t>(i) * 100, i))
      last = i;
  }
  if (last < 0) {
    status_ = Erased(region, global_storage::kStorageSize)
        ? kStorageNoConfiguration : kStorageCorrupt;
    return status_;
  }
  for (int16_t i = 0; i <= last; ++i) {
    if (!LegacyChecksumAndVersion(region + i * 100, i)) {
      status_ = kStorageCorrupt;
      return status_;
    }
  }
  for (int16_t i = last + 1; i < global_storage::kLegacyRecordCount; ++i) {
    const uint8_t* record = region + i * 100;
    // The original writer programs the version last. Accept one unfinished
    // next record, but reject any later occupied slot or inconsistent footer.
    if (i == last + 1 && Read16(record + 98) == 0xffff) continue;
    if (!Erased(record, 100)) {
      status_ = kStorageCorrupt;
      return status_;
    }
  }
  if (!Erased(region + 4000, 96) ||
      !ValidateData(region + last * 100)) {
    status_ = kStorageCorrupt;
    return status_;
  }
  memcpy(&data_, region + last * 100, sizeof(data_));
  loaded_ = true;
  status_ = kStorageLegacyReadOnly;
  CheckPaques();
  return status_;
}

Settings::SaveResult Settings::UnavailableSaveResult() const {
  if (!loaded_) return kSaveNoConfiguration;
  if (status_ == kStorageNewReady || status_ == kStorageNewDegraded)
    return kSaveBackendUnavailable;
  return kSaveReadOnly;
}

bool Settings::CanWriteSnapshots() const {
  return CanWriteSnapshotsFromMemory(
      reinterpret_cast<const uint8_t*>(global_storage::kStorageBase),
      global_storage::kStorageSize);
}

bool Settings::CanWriteSnapshotsFromMemory(const uint8_t* region,
                                            uint16_t length) const {
  if (!loaded_ || status_ != kStorageNewReady) return false;
  if (!region || length != global_storage::kStorageSize) return false;
  const uint8_t* a = region;
  const uint8_t* b = region + 2048;
  if (!global_storage::ValidatePage(a, global_storage::kPageSize, 0) ||
      !global_storage::ValidatePage(b, global_storage::kPageSize, 0) ||
      !global_storage::HasMigrationCompleteMarker(a, global_storage::kPageSize) ||
      !global_storage::HasMigrationCompleteMarker(b, global_storage::kPageSize))
    return false;
  const uint8_t* const ca = a + global_storage::kDataOffset + 20;
  const uint8_t* const cb = b + global_storage::kDataOffset + 20;
  const uint8_t* const current =
      reinterpret_cast<const uint8_t*>(&data_) + 20;
  return memcmp(ca, cb, 20) == 0 && memcmp(ca, current, 20) == 0;
}

Settings::SaveResult Settings::Save() {
  return UnavailableSaveResult();
}

Settings::SaveResult Settings::Reset() {
  // Reset must eventually stage defaults while copying calibration bytes
  // 20..39 from the active validated bank. Until that writer exists, leave
  // all 96 bytes unchanged and report the same failure as Save().
  return UnavailableSaveResult();
}

Settings::SaveResult Settings::Calibrate(
    int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t) {
  // A calibration change needs its own verified transaction. The current
  // global writer rejects changed calibration, so do not alter RAM either.
  return UnavailableSaveResult();
}

void Settings::CheckPaques() {
  paques_ = !strcmp(data_.marquee_text, "49");
}

const char* const boolean_values[] = { "OFF ", "ON " };
const char* const intensity_values[] = {
    "OFF ",
    "   1",
    "   2",
    "   3",
    "FULL" };

const char* const zero_to_fifteen_values[] = {
    "   0",
    "   1",
    "   2",
    "   3",
    "   4",
    "   5",
    "   6",
    "   7",
    "   8",
    "   9",
    "  10",
    "  11",
    "  12",
    "  13",
    "  14",
    "  15"};

const char* const algo_values[] = {
    "CSAW",
    "^\x88\x8D_",
    "\x88\x8A\x8C\x8D",
    "FOLD",
    "\x8E\x8E\x8E\x8E",
    "SUB\x8C",
    "SUB\x88",
    "SYN\x8C",
    "SYN\x88",
    "\x88\x88x3",
    "\x8C_x3",
    "/\\x3",
    "SIx3",
    "RING",
    "\x88\x89\x88\x89",
    "\x88\x88\x8E\x8E",
    "TOY*",
    "ZLPF",
    "ZDRV",
    "ZBPF",
    "ZHPF",
    "VOSM",
    "VOWL",
    "VFOF",
    "HARM",
    "FM  ",
    "FBFM",
    "WTFM",
    "PLUK",
    "BOWD",
    "BLOW",
    "FLUT",
    "BELL",
    "DRUM",
    "KICK",
    "CYMB",
    "SNAR",
    "WTBL",
    "WMAP",
    "WLIN",
    "WTx4",
    "NOIS",
    "TWNQ",
    "CLKN",
    "CLOU",
    "PRTC",
    "QPSK",
    "????",  // Original QUESTION_MARK ID 47, not selectable.
    "INHR",
    "FMBS",
    "2XM ",
    "KSTR",
    "EBSL",
    "EBCM",
    "EBIN",
    "PKCL",
    "PKMT",
    "EBSM",
    "UNAV",  // Reserved 58
    "BASM",  // Experimental Basimilus Metal, ID 59
    "CURS",  // Cursus W/F/D, ID 60
};

const char* const bits_values[] = {
    "2BIT",
    "3BIT",
    "4BIT",
    "6BIT",
    "8BIT",
    "12B",
    "16B " };
    
const char* const rates_values[] = {
    "4KHZ",
    "8KHZ",
    "16K ",
    "24K ",
    "32K ",
    "48K ",
    "96K " };
    
const char* const quantization_values[] = {
    "OFF ",
    "SEMI",
    "IONI",
    "DORI",
    "PHRY",
    "LYDI",
    "MIXO",
    "AEOL",
    "LOCR",
    "BLU+",
    "BLU-",
    "PEN+",
    "PEN-",
    "FOLK",
    "JAPA",
    "GAME",
    "GYPS",
    "ARAB",
    "FLAM",
    "WHOL",
    "PYTH",
    "EB/4",
    "E /4",
    "EA/4",
    "BHAI",
    "GUNA",
    "MARW",
    "SHRI",
    "PURV",
    "BILA",
    "YAMA",
    "KAFI",
    "BHIM",
    "DARB",
    "RAGE",
    "KHAM",
    "MIMA",
    "PARA",
    "RANG",
    "GANG",
    "KAME",
    "PAKA",
    "NATB",
    "KAUN",
    "BAIR",
    "BTOD",
    "CHAN",
    "KTOD",
    "JOGE" };

const char* const trig_source_values[] = { "EXT.", "AUTO" };

const char* const pitch_range_values[] = {
    "EXT.",
    "FREE",
    "XTND",
    "440 ",
    "LFO "
};

const char* const octave_values[] = { "-2", "-1", "0", "1", "2" };

const char* const trig_delay_values[] = {
    "NONE",
    "125u",
    "250u",
    "500u",
    "1ms ",
    "2ms ",
    "4ms "
};

const char* const brightness_values[] = {
    "\xff   ",
    "\xff\xff  ",
    "\xff\xff\xff\xff",
};

const char* const note_values[] = {
    "C",
    "Db",
    "D",
    "Eb",
    "E",
    "F",
    "Gb",
    "G",
    "Ab",
    "A",
    "Bb",
    "B",
};

/* static */
const char* const cursus_mode_values[] = { "WLSH", "FOUR", "DAUB" };
const SettingMetadata Settings::metadata_[] = {
  { 0, MACRO_OSC_SHAPE_CURSUS, "WAVE", algo_values },
  { 0, RESOLUTION_LAST - 1, "BITS", bits_values },
  { 0, SAMPLE_RATE_LAST - 1, "RATE", rates_values },
  { 0, 15, "\x8F""TIM", zero_to_fifteen_values },
  { 0, 1, "TSRC", trig_source_values },
  { 0, 6, "TDLY", trig_delay_values },
  { 0, 1, "META", boolean_values },
  { 0, 3, "RANG", pitch_range_values },
  { 0, 4, "OCTV", octave_values },
  { 0, 48, "QNTZ", NULL },
  { 0, 1, "FLAT", boolean_values },
  { 0, 4, "DRFT", intensity_values },
  { 0, 4, "SIGN", intensity_values },
  { 0, 2, "BRIG", brightness_values },
  { 0, 15, "\x8F""ATT", zero_to_fifteen_values },
  { 0, 15, "\x8F""DEC", zero_to_fifteen_values },
  { 0, 15, "\x8F""FM ", zero_to_fifteen_values },
  { 0, 15, "\x8F""COL", zero_to_fifteen_values },
  { 0, 1, "\x8F""VCA", boolean_values },
  { 0, 11, "ROOT", NULL },
  { 0, 0, "CAL.", NULL },
  { 0, 0, "    ", NULL },  // Placeholder for CV tester
  { 0, 0, "    ", NULL },  // Placeholder for marquee
  { 0, 0, "v1.9", NULL },  // Placeholder for version string
  { 0, 2, "CURS", cursus_mode_values },
};

/* static */
const Setting Settings::settings_order_[] = {
  SETTING_OSCILLATOR_SHAPE,
  SETTING_CURSUS_MODE,
  SETTING_META_MODULATION,
  SETTING_RESOLUTION,
  SETTING_SAMPLE_RATE,
  SETTING_TRIG_SOURCE,
  SETTING_TRIG_DELAY,
  SETTING_PITCH_RANGE,
  SETTING_PITCH_OCTAVE,
  SETTING_VCO_FLATTEN,
  SETTING_VCO_DRIFT,
  SETTING_SIGNATURE,
  SETTING_BRIGHTNESS,
  SETTING_CALIBRATION,
  SETTING_CV_TESTER,
  SETTING_MARQUEE,
  SETTING_VERSION,
};

/* extern */
Settings settings;

}  // namespace braids
