// Offline PLK2 DSP prototype. This component is not part of the firmware build.
#ifndef BRAIDS_PLK2_DSP_PROTOTYPE_H_
#define BRAIDS_PLK2_DSP_PROTOTYPE_H_

#include <stddef.h>
#include <stdint.h>

namespace braids_prototype {

static const size_t kPlk2VoiceCount = 4;
static const size_t kPlk2LineStride = 1025;
static const size_t kPlk2LineStorage = kPlk2VoiceCount * kPlk2LineStride;
static const size_t kPlk2BlockSize = 24;

// Keeps the existing PluckState prefix, then stores controls and a short
// per-voice steal transition. A future integration can extend that state type
// and keep using its four-element union member; it must not alias struct types.
struct Plk2VoiceState {
  uint32_t size;
  uint32_t write_ptr;
  uint32_t shift;
  uint32_t mask;
  uint32_t pluck_position;
  uint32_t initialization_ptr;
  uint32_t phase;
  uint32_t phase_increment;
  uint32_t max_phase_increment;
  int16_t previous_sample;
  uint8_t polyphony_assigner;
  uint16_t damp;
  uint16_t decay_gain;
  int16_t steal_tail_sample;
  uint8_t steal_fade_remaining;
};

class Plk2Dsp {
 public:
  Plk2Dsp();

  // State and line storage are supplied by the caller so the prototype can
  // reuse Braids' already reserved state and delay-line memory when integrated.
  bool Init(Plk2VoiceState* voices, int16_t* delay_lines, uint32_t seed);
  void SetPitchIncrement(uint32_t phase_increment);
  void SetControls(uint16_t damp, uint16_t decay);
  void SetMixGain(uint16_t gain_q15);
  bool Trigger();
  bool Render(int16_t* output, size_t output_samples);

  uint8_t active_voice() const { return active_voice_; }
  const Plk2VoiceState* voices() const { return voices_; }

 private:
  uint32_t RandomWord();
  int16_t RandomSample();
  uint16_t DecayGain(uint16_t decay, uint32_t phase_increment) const;
  static int16_t Clip(int32_t sample);
  static int16_t Interpolate(const int16_t* line, uint32_t phase,
                             uint32_t shift);

  Plk2VoiceState* voices_;
  int16_t* delay_lines_;
  uint32_t rng_state_;
  uint32_t phase_increment_;
  uint16_t damp_;
  uint16_t decay_;
  uint16_t mix_gain_;
  uint8_t active_voice_;
  int16_t previous_output_sample_;
  bool initialized_;
};

}  // namespace braids_prototype

#endif  // BRAIDS_PLK2_DSP_PROTOTYPE_H_
