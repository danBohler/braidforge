// Audio transition and captured candidate for explicit snapshot SAVE.
#ifndef BRAIDS_AUDIO_SAVE_TRANSITION_H_
#define BRAIDS_AUDIO_SAVE_TRANSITION_H_

#include <stdint.h>

#include "braids/snapshot_codec.h"

namespace braids {

class AudioSaveTransition {
 public:
  enum State {
    kIdle, kCapture, kFadeOut, kParkRequested, kAudioParked,
    kStorageSimulated, kVerifySimulated, kStoragePhysical, kFadeIn,
    kComplete, kError, kUncertain, kSpiFault, kSpiRecoveryRequested,
    kFlashFault, kFlashRecoveryRequested
  };
  enum Result {
    kSimulatedOk, kSimulatedStorageError, kSimulatedVerifyError,
    kSimulatedUncertain, kSimulatedNotPersistent
  };

  AudioSaveTransition() : state_(kIdle), gain_(32768), remaining_ms_(0),
                          slot_(0), timbre_adc_(0), color_adc_(0),
                          result_(kSimulatedNotPersistent) { }

  bool BeginCapture(const snapshot_codec::Snapshot& sound, uint8_t slot,
                    uint16_t effective_timbre, uint16_t effective_color,
                    uint16_t timbre_adc = 0, uint16_t color_adc = 0);
  void BeginFadeOut();
  // Called once per DAC sample from TIM1; bounded arithmetic, no storage work.
  int16_t ProcessSample(int16_t sample);
  void MarkParked();
  void BeginSimulatedStorage(uint16_t duration_ms);
  // Explicit elapsed time for native simulation only. Physical storage
  // signals completion directly and never uses this as a FLASH timeout.
  void AdvanceSimulated(uint16_t elapsed_ms);
  void FinishSimulated(Result result);
  void BeginPhysicalStorage();
  void FinishPhysical(Result result);
  void LatchFlashFault();
  bool RequestFlashRecovery();
  void ConfirmFlashRecovery();
  void Abort();
  // A failed SPI completion check keeps TIM1 parked. Recovery requires an
  // explicit request and a newly verified midpoint transfer.
  void LatchSpiFault();
  bool RequestSpiRecovery();
  void ConfirmSpiRecovery();
  void Reset();

  template<class IsBusy>
  static bool WaitForSpiIdle(IsBusy& is_busy, uint16_t max_polls) {
    for (uint16_t i = 0; i < max_polls; ++i) {
      if (!is_busy()) return true;
    }
    return false;
  }

  State state() const { return static_cast<State>(state_); }
  bool busy() const {
    return (state_ >= kCapture && state_ <= kFadeIn) ||
        state_ == kSpiFault || state_ == kSpiRecoveryRequested ||
        state_ == kFlashFault || state_ == kFlashRecoveryRequested;
  }
  bool parked() const {
    return (state_ >= kAudioParked && state_ <= kStoragePhysical) ||
        state_ == kSpiFault || state_ == kSpiRecoveryRequested ||
        state_ == kFlashFault || state_ == kFlashRecoveryRequested;
  }
  uint16_t gain() const { return gain_; }
  uint8_t slot() const { return slot_; }
  Result result() const { return result_; }
  const snapshot_codec::Snapshot& captured() const { return captured_; }
  uint16_t timbre_adc() const { return timbre_adc_; }
  uint16_t color_adc() const { return color_adc_; }

 private:
  volatile uint8_t state_;
  volatile uint16_t gain_;
  uint16_t remaining_ms_;
  uint8_t slot_;
  uint16_t timbre_adc_;
  uint16_t color_adc_;
  Result result_;
  snapshot_codec::Snapshot captured_;
};

extern AudioSaveTransition audio_save_transition;

}  // namespace braids
#endif  // BRAIDS_AUDIO_SAVE_TRANSITION_H_
