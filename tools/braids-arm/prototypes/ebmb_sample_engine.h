// Fixed-point EBSM engine, included by braids/experimental_07b8.cc.
#ifndef BRAIDS_PROTOTYPE_EBMB_SAMPLE_ENGINE_H_
#define BRAIDS_PROTOTYPE_EBMB_SAMPLE_ENGINE_H_

#include <stddef.h>
#include <stdint.h>

namespace braids_sample_prototype {

class EbmbSampleEngine {
 public:
  EbmbSampleEngine();
  void Init();
  // Q32 cycles per output sample at 96 kHz, as used by Braids.
  void SetPitchIncrement(uint32_t increment);
  void SetControls(uint16_t timbre, uint16_t color);
  void SetHybrid(bool enabled) { hybrid_ = enabled; }
  void Trigger();
  void Render(int16_t* output, size_t size);

 private:
  static int16_t Clip(int32_t value);
  int32_t TableSample() const;
  int32_t AttackSample() const;

  uint32_t pitch_increment_;
  uint32_t body_phase_;
  uint32_t attack_phase_q16_;
  uint32_t attack_step_q16_;
  int32_t lowpass_state_;
  uint16_t timbre_;
  uint16_t color_;
  uint16_t fade_start_;
  uint16_t fade_end_;
  uint16_t fade_step_q15_;
  uint8_t crush_bits_;
  bool hybrid_;
};

}  // namespace braids_sample_prototype
#endif
