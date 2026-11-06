// Offline PLK2 2.0 experiments. Excluded from the firmware makefile.
#ifndef BRAIDS_PROTOTYPE_PLK2_20_DSP_H_
#define BRAIDS_PROTOTYPE_PLK2_20_DSP_H_

#include "braids/plk2_dsp.h"

namespace braids_prototype {

using braids::Plk2VoiceState;
static const size_t kPlk2VoiceCount = braids::kPlk2VoiceCount;
static const size_t kPlk2LineStorage = braids::kPlk2LineStorage;
static const size_t kPlk2LineStride = braids::kPlk2LineStride;

enum Plk20Mode { kClassic, kMetal };

class Plk2Dsp {
 public:
  explicit Plk2Dsp(Plk20Mode mode);
  bool Init(Plk2VoiceState* voices, int16_t* delay_lines, uint32_t seed);
  void SetPitchIncrement(uint32_t phase_increment);
  void SetControls(uint16_t damp, uint16_t decay);
  void SetMixGain(uint16_t gain_q15);
  bool Trigger();
  bool Render(int16_t* output, size_t output_samples);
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
  uint16_t nominal_mix_gain_;
  uint8_t blocks_since_trigger_;
  uint8_t active_voice_;
  uint16_t previous_line_size_[kPlk2VoiceCount];
  uint16_t previous_line_start_[kPlk2VoiceCount];
  int16_t previous_output_sample_;
  bool initialized_;
  Plk20Mode mode_;
};

}  // namespace braids_prototype

#endif  // BRAIDS_PROTOTYPE_PLK2_20_DSP_H_
