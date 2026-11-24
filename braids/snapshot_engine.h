// Active snapshot state and explicit transactional save for Braids.
#ifndef BRAIDS_SNAPSHOT_ENGINE_H_
#define BRAIDS_SNAPSHOT_ENGINE_H_

#include "braids/settings.h"
#include "braids/snapshot_reader.h"

namespace braids { namespace snapshot_backend { class PageBackend; } }

namespace braids {

enum SnapshotSaveResult {
  kSnapshotSaveOk,
  kSnapshotSaveDisabled,
  kSnapshotSaveNoActive,
  kSnapshotSaveInvalid,
  kSnapshotSaveFailed,
  kSnapshotSaveUncertain
};

class SnapshotEngine {
 public:
  SnapshotEngine()
      : open_status_(snapshot_reader::kOpenNoValidBank),
        active_(false), empty_selected_(false), transient_(false),
        save_fault_latched_(false), slot_(0) { }

  // Open once outside the audio interrupt. No preset is loaded automatically.
  snapshot_reader::OpenResult OpenFlash();
  snapshot_reader::OpenResult OpenMemory(const uint8_t* bank_a,
                                         const uint8_t* bank_b);
  // The two ADC readings must be current when a slot is selected. Failed
  // selections leave the active sound and its ADC reference unchanged.
  snapshot_reader::SlotResult LoadSlot(uint8_t slot, uint16_t timbre_adc,
                                       uint16_t color_adc,
                                       const Settings& settings);
  // An empty slot is a selected destination, not a valid loaded snapshot.
  // Selection changes no persistent bytes and silences the audio output.
  snapshot_reader::SlotResult SelectEmptySlot(uint8_t slot);
  // The first SHAPE edit creates an unsaved working sound in that slot.
  bool BeginFromEmpty(uint8_t shape, uint16_t timbre_adc,
                      uint16_t color_adc, const Settings& settings);
  // Start an unsaved working sound from the global SHAPE and live controls.
  // This does not select a slot or change persistent data.
  bool BeginTransient(uint16_t timbre_adc, uint16_t color_adc,
                      const Settings& settings);
  snapshot_reader::SlotResult InspectSlot(
      uint8_t slot, snapshot_codec::Snapshot* output) const {
    return reader_.ReadSlot(slot, output);
  }

  bool has_active_snapshot() const { return active_; }
  bool has_selection() const {
    return (active_ && !transient_) || empty_selected_;
  }
  bool transient() const { return transient_; }
  bool selected_empty() const { return empty_selected_; }
  bool audio_muted() const { return empty_selected_ && !active_; }
  snapshot_reader::OpenResult open_status() const { return open_status_; }
  uint8_t active_slot() const { return slot_; }
  const snapshot_codec::Snapshot* active_snapshot() const {
    return active_ ? &snapshot_ : 0;
  }
  bool dirty() const;
  MacroOscillatorShape shape_or(MacroOscillatorShape fallback) const {
    return active_ ? static_cast<MacroOscillatorShape>(snapshot_.shape)
                   : fallback;
  }
  // Existing SHAPE editor uses this when a snapshot is active. The original
  // global SettingsData.shape is never changed by a snapshot selection.
  bool SetShape(uint8_t shape);
  bool SetParameter(uint8_t index, uint16_t value);
  // Change the virtual base at the current calibrated ADC position. Future
  // ADC/CV movement remains relative; current CV is not stored in the base.
  bool ApplyRandomized(uint8_t shape, uint16_t timbre, uint16_t color,
                       uint16_t timbre_adc, uint16_t color_adc,
                       const Settings& settings);
  bool SetName(const char* name);
  // active_snapshot() exposes the editable base. Parameter() is the effective
  // DSP value after combined pot/CV movement and clipping. At confirmation,
  // save the effective values at these ADC readings, including any CV phase.
  // On success, re-anchor the base at the same readings.
  SnapshotSaveResult SaveSlot(snapshot_backend::PageBackend* backend,
                              uint8_t target_slot, uint16_t timbre_adc,
                              uint16_t color_adc, const Settings& settings);
  // The UI captures the effective sound before parking audio. This entry
  // point never samples ADC or reads SettingsData from the inactive bank.
  SnapshotSaveResult SaveCapturedSlot(
      snapshot_backend::PageBackend* backend, uint8_t target_slot,
      const snapshot_codec::Snapshot& captured, uint16_t timbre_adc,
      uint16_t color_adc, const Settings& settings);
  bool save_fault_latched() const { return save_fault_latched_; }

  // Add calibrated ADC changes since load or the last randomized edit to the
  // virtual base. Pot and CV remain combined in the ADC value.
  uint16_t Parameter(uint8_t index, uint16_t adc_code,
                     const Settings& settings) const;

 private:
  snapshot_reader::Reader reader_;
  snapshot_codec::Snapshot snapshot_;
  int32_t adc_reference_[2];
  snapshot_reader::OpenResult open_status_;
  bool active_;
  bool empty_selected_;
  bool transient_;
  bool save_fault_latched_;
  uint8_t slot_;
  uint8_t saved_shape_;
  uint16_t saved_timbre_;
  uint16_t saved_color_;
  char saved_name_[snapshot_codec::kNameLength + 1];
};

extern SnapshotEngine snapshot_engine;

}  // namespace braids
#endif  // BRAIDS_SNAPSHOT_ENGINE_H_
