#include "braids/audio_save_transition.h"

namespace braids {

AudioSaveTransition audio_save_transition;

bool AudioSaveTransition::BeginCapture(
    const snapshot_codec::Snapshot& sound, uint8_t slot,
    uint16_t effective_timbre, uint16_t effective_color,
    uint16_t timbre_adc, uint16_t color_adc) {
  if (state_ != kIdle || slot >= snapshot_codec::kSlotCount ||
      sound.shape > snapshot_codec::kMaxShape ||
      effective_timbre > 32767 || effective_color > 32767) return false;
  captured_ = sound;
  captured_.timbre = effective_timbre;
  captured_.color = effective_color;
  slot_ = slot;
  timbre_adc_ = timbre_adc;
  color_adc_ = color_adc;
  result_ = kSimulatedNotPersistent;
  gain_ = 32768;
  remaining_ms_ = 0;
  state_ = kCapture;
  return true;
}

void AudioSaveTransition::BeginFadeOut() {
  if (state_ == kCapture) state_ = kFadeOut;
}

int16_t AudioSaveTransition::ProcessSample(int16_t sample) {
  const State current = state();
  if (current == kFadeOut) {
    gain_ -= 128;
    if (gain_ == 0) state_ = kParkRequested;
  } else if (current == kFadeIn) {
    gain_ += 128;
    if (gain_ == 32768) {
      state_ = result_ == kSimulatedOk ? kComplete :
          result_ == kSimulatedUncertain ? kUncertain : kError;
    }
  } else if ((current >= kParkRequested && current <= kStoragePhysical) ||
             current == kSpiFault || current == kSpiRecoveryRequested ||
             current == kFlashFault || current == kFlashRecoveryRequested) {
    return 0;
  }
  return static_cast<int16_t>(
      (static_cast<int32_t>(sample) * gain_) / 32768);
}

void AudioSaveTransition::MarkParked() {
  if (state_ == kParkRequested && gain_ == 0) state_ = kAudioParked;
}

void AudioSaveTransition::BeginSimulatedStorage(uint16_t duration_ms) {
  if (state_ != kAudioParked) return;
  remaining_ms_ = duration_ms;
  state_ = duration_ms ? kStorageSimulated : kVerifySimulated;
}

void AudioSaveTransition::AdvanceSimulated(uint16_t elapsed_ms) {
  if (state_ != kStorageSimulated) return;
  if (elapsed_ms >= remaining_ms_) {
    remaining_ms_ = 0;
    state_ = kVerifySimulated;
  } else {
    remaining_ms_ -= elapsed_ms;
  }
}

void AudioSaveTransition::FinishSimulated(Result result) {
  if (state_ != kVerifySimulated) return;
  result_ = result;
  gain_ = 0;
  state_ = kFadeIn;
}

void AudioSaveTransition::BeginPhysicalStorage() {
  if (state_ == kAudioParked) state_ = kStoragePhysical;
}

void AudioSaveTransition::FinishPhysical(Result result) {
  if (state_ != kStoragePhysical) return;
  result_ = result;
  gain_ = 0;
  state_ = kFadeIn;
}

void AudioSaveTransition::LatchFlashFault() {
  if (state_ != kStoragePhysical && state_ != kFlashRecoveryRequested) return;
  result_ = kSimulatedUncertain;
  gain_ = 0;
  state_ = kFlashFault;
}

bool AudioSaveTransition::RequestFlashRecovery() {
  if (state_ != kFlashFault) return false;
  state_ = kFlashRecoveryRequested;
  return true;
}

void AudioSaveTransition::ConfirmFlashRecovery() {
  if (state_ == kFlashRecoveryRequested) state_ = kFadeIn;
}

void AudioSaveTransition::Abort() {
  if (!busy() || state_ == kSpiFault ||
      state_ == kSpiRecoveryRequested || state_ == kFlashFault ||
      state_ == kFlashRecoveryRequested) return;
  result_ = kSimulatedStorageError;
  if (state_ == kCapture) {
    state_ = kError;
  } else {
    // Reverse from the current gain if fade-out was still in progress.
    // Parked states already have zero gain.
    state_ = kFadeIn;
  }
}

void AudioSaveTransition::LatchSpiFault() {
  if (state_ != kParkRequested && state_ != kSpiRecoveryRequested &&
      state_ != kFlashRecoveryRequested) return;
  result_ = kSimulatedStorageError;
  gain_ = 0;
  state_ = kSpiFault;
}

bool AudioSaveTransition::RequestSpiRecovery() {
  if (state_ != kSpiFault) return false;
  state_ = kSpiRecoveryRequested;
  return true;
}

void AudioSaveTransition::ConfirmSpiRecovery() {
  if (state_ == kSpiRecoveryRequested) state_ = kFadeIn;
}

void AudioSaveTransition::Reset() {
  if (state_ == kComplete || state_ == kError || state_ == kUncertain) {
    state_ = kIdle;
    gain_ = 32768;
  }
}

}  // namespace braids
