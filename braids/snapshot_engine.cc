#include "braids/snapshot_engine.h"

#include "braids/snapshot_backend.h"
#include "braids/snapshot_writer.h"

namespace braids {

snapshot_reader::OpenResult SnapshotEngine::OpenFlash() {
  active_ = false;
  empty_selected_ = false;
  transient_ = false;
  save_fault_latched_ = false;
  open_status_ = reader_.OpenFlash();
  return open_status_;
}

snapshot_reader::OpenResult SnapshotEngine::OpenMemory(const uint8_t* bank_a,
                                                       const uint8_t* bank_b) {
  active_ = false;
  empty_selected_ = false;
  transient_ = false;
  save_fault_latched_ = false;
  open_status_ = reader_.OpenMemory(
      bank_a, bank_b, snapshot_codec::kFlashPageSize);
  return open_status_;
}

snapshot_reader::SlotResult SnapshotEngine::LoadSlot(
    uint8_t slot, uint16_t timbre_adc, uint16_t color_adc,
    const Settings& settings) {
  snapshot_codec::Snapshot candidate;
  snapshot_reader::SlotResult result = reader_.ReadSlot(slot, &candidate);
  if (result != snapshot_reader::kSlotReady) return result;

  // Commit state only after the entire record and SHAPE have been checked.
  adc_reference_[0] = settings.adc_to_parameter(0, timbre_adc);
  adc_reference_[1] = settings.adc_to_parameter(1, color_adc);
  snapshot_ = candidate;
  saved_shape_ = candidate.shape;
  saved_timbre_ = candidate.timbre;
  saved_color_ = candidate.color;
  for (uint8_t i = 0; i <= snapshot_codec::kNameLength; ++i) {
    saved_name_[i] = candidate.name[i];
  }
  slot_ = slot;
  active_ = true;
  empty_selected_ = false;
  transient_ = false;
  return snapshot_reader::kSlotReady;
}

snapshot_reader::SlotResult SnapshotEngine::SelectEmptySlot(uint8_t slot) {
  snapshot_codec::Snapshot ignored;
  const snapshot_reader::SlotResult result = reader_.ReadSlot(slot, &ignored);
  if (result != snapshot_reader::kSlotEmpty) return result;
  slot_ = slot;
  active_ = false;
  empty_selected_ = true;
  transient_ = false;
  return result;
}

bool SnapshotEngine::BeginFromEmpty(uint8_t shape, uint16_t timbre_adc,
                                    uint16_t color_adc,
                                    const Settings& settings) {
  if (!empty_selected_ || active_ || slot_ >= snapshot_codec::kSlotCount ||
      !IsShapeSelectable(shape)) return false;
  snapshot_codec::Snapshot sound = {
    shape, Parameter(0, timbre_adc, settings),
    Parameter(1, color_adc, settings), { 0 }
  };
  sound.name[0] = 'P';
  sound.name[1] = '0' + (slot_ + 1) / 10;
  sound.name[2] = '0' + (slot_ + 1) % 10;
  adc_reference_[0] = settings.adc_to_parameter(0, timbre_adc);
  adc_reference_[1] = settings.adc_to_parameter(1, color_adc);
  snapshot_ = sound;
  active_ = true;
  transient_ = false;
  return true;
}

bool SnapshotEngine::BeginTransient(uint16_t timbre_adc, uint16_t color_adc,
                                    const Settings& settings) {
  if (active_) return true;
  if (empty_selected_ || !IsShapeSelectable(settings.shape())) return false;
  snapshot_codec::Snapshot sound = {
    static_cast<uint8_t>(settings.shape()),
    Parameter(0, timbre_adc, settings), Parameter(1, color_adc, settings), { 0 }
  };
  adc_reference_[0] = settings.adc_to_parameter(0, timbre_adc);
  adc_reference_[1] = settings.adc_to_parameter(1, color_adc);
  snapshot_ = sound;
  active_ = true;
  transient_ = true;
  return true;
}

bool SnapshotEngine::SetShape(uint8_t shape) {
  if (!active_ || !IsShapeSelectable(shape)) return false;
  snapshot_.shape = shape;
  return true;
}

bool SnapshotEngine::SetParameter(uint8_t index, uint16_t value) {
  if (!active_ || index >= 2 || value > 32767) return false;
  if (index == 0) {
    snapshot_.timbre = value;
  } else {
    snapshot_.color = value;
  }
  return true;
}

bool SnapshotEngine::ApplyRandomized(
    uint8_t shape, uint16_t timbre, uint16_t color,
    uint16_t timbre_adc, uint16_t color_adc, const Settings& settings) {
  if (!active_ || !IsShapePlayable(shape) ||
      timbre > 32767 || color > 32767) return false;
  const int32_t timbre_reference =
      settings.adc_to_parameter(0, timbre_adc);
  const int32_t color_reference =
      settings.adc_to_parameter(1, color_adc);
  snapshot_.shape = shape;
  snapshot_.timbre = timbre;
  snapshot_.color = color;
  adc_reference_[0] = timbre_reference;
  adc_reference_[1] = color_reference;
  return true;
}

bool SnapshotEngine::SetName(const char* name) {
  if (!active_ || name == 0) return false;
  snapshot_codec::Snapshot candidate = snapshot_;
  bool ended = false;
  for (uint8_t i = 0; i <= snapshot_codec::kNameLength; ++i) {
    const char c = ended ? '\0' : name[i];
    if (c == '\0') ended = true;
    candidate.name[i] = c;
  }
  if (!ended) return false;
  for (int8_t i = snapshot_codec::kNameLength - 1; i >= 0; --i) {
    if (candidate.name[i] != ' ' && candidate.name[i] != '\0') break;
    candidate.name[i] = '\0';
  }
  uint8_t record[snapshot_codec::kRecordSize];
  if (snapshot_codec::EncodeRecord(slot_, candidate, record) !=
      snapshot_codec::kOk) return false;
  snapshot_ = candidate;
  return true;
}

bool SnapshotEngine::dirty() const {
  if (!active_) return false;
  if (empty_selected_) return true;
  if (snapshot_.shape != saved_shape_ ||
      snapshot_.timbre != saved_timbre_ ||
      snapshot_.color != saved_color_) return true;
  for (uint8_t i = 0; i <= snapshot_codec::kNameLength; ++i) {
    if (snapshot_.name[i] != saved_name_[i]) return true;
  }
  return false;
}

SnapshotSaveResult SnapshotEngine::SaveSlot(
    snapshot_backend::PageBackend* backend, uint8_t target_slot,
    uint16_t timbre_adc, uint16_t color_adc, const Settings& settings) {
  if (!active_) return kSnapshotSaveNoActive;
  if (target_slot >= snapshot_codec::kSlotCount ||
      !IsShapePlayable(snapshot_.shape)) return kSnapshotSaveInvalid;
  snapshot_codec::Snapshot candidate = snapshot_;
  candidate.timbre = Parameter(0, timbre_adc, settings);
  candidate.color = Parameter(1, color_adc, settings);
  return SaveCapturedSlot(backend, target_slot, candidate,
                          timbre_adc, color_adc, settings);
}

SnapshotSaveResult SnapshotEngine::SaveCapturedSlot(
    snapshot_backend::PageBackend* backend, uint8_t target_slot,
    const snapshot_codec::Snapshot& candidate, uint16_t timbre_adc,
    uint16_t color_adc, const Settings& settings) {
  if (backend == 0) return kSnapshotSaveDisabled;
  if (save_fault_latched_ || open_status_ != snapshot_reader::kOpenReady)
    return kSnapshotSaveFailed;
  if (target_slot >= snapshot_codec::kSlotCount ||
      !IsShapePlayable(candidate.shape) || candidate.timbre > 32767 ||
      candidate.color > 32767) return kSnapshotSaveInvalid;
  uint8_t record[snapshot_codec::kRecordSize];
  if (snapshot_codec::EncodeRecord(target_slot, candidate, record) !=
      snapshot_codec::kOk) return kSnapshotSaveInvalid;
  snapshot_writer::SaveResult result = snapshot_writer::SaveSlot(
      *backend, &reader_, target_slot, candidate);
  if (result != snapshot_writer::kSaveOk) {
    save_fault_latched_ = true;
    return result == snapshot_writer::kSaveCommitFailure ||
           result == snapshot_writer::kSavePostCommitFailure ||
           result == snapshot_writer::kSaveReopenFailure
        ? kSnapshotSaveUncertain : kSnapshotSaveFailed;
  }
  open_status_ = reader_.OpenMemory(
      backend->PageView(snapshot_reader::kBankA),
      backend->PageView(snapshot_reader::kBankB), snapshot_codec::kFlashPageSize);
  if (open_status_ != snapshot_reader::kOpenReady) {
    save_fault_latched_ = true;
    return kSnapshotSaveUncertain;
  }
  snapshot_codec::Snapshot verified;
  if (reader_.ReadSlot(target_slot, &verified) != snapshot_reader::kSlotReady ||
      verified.shape != candidate.shape ||
      verified.timbre != candidate.timbre ||
      verified.color != candidate.color) {
    save_fault_latched_ = true;
    return kSnapshotSaveUncertain;
  }
  for (uint8_t i = 0; i <= snapshot_codec::kNameLength; ++i) {
    if (verified.name[i] != candidate.name[i]) {
      save_fault_latched_ = true;
      return kSnapshotSaveUncertain;
    }
  }
  snapshot_ = candidate;
  adc_reference_[0] = settings.adc_to_parameter(0, timbre_adc);
  adc_reference_[1] = settings.adc_to_parameter(1, color_adc);
  slot_ = target_slot;
  active_ = true;
  empty_selected_ = false;
  transient_ = false;
  saved_shape_ = candidate.shape;
  saved_timbre_ = candidate.timbre;
  saved_color_ = candidate.color;
  for (uint8_t i = 0; i <= snapshot_codec::kNameLength; ++i) {
    saved_name_[i] = candidate.name[i];
  }
  return kSnapshotSaveOk;
}

uint16_t SnapshotEngine::Parameter(uint8_t index, uint16_t adc_code,
                                   const Settings& settings) const {
  if (index >= 2) return 0;
  int32_t value = settings.adc_to_parameter(index, adc_code);
  if (active_) {
    value += static_cast<int32_t>(index == 0
        ? snapshot_.timbre : snapshot_.color) - adc_reference_[index];
  }
  if (value < 0) value = 0;
  if (value > 32767) value = 32767;
  return static_cast<uint16_t>(value);
}

}  // namespace braids
