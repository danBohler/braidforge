// Offline INHR/FMBS control-law prototypes. Never linked into production.
#ifndef BRAIDS_INHR_FMBS_20_DSP_H_
#define BRAIDS_INHR_FMBS_20_DSP_H_

#include <stddef.h>
#include <stdint.h>

namespace braids_prototype {

class Inhr20Dsp {
 public:
  void Init();
  void SetPitch(uint32_t increment);
  void SetControls(uint16_t timbre, uint16_t color);
  void Configure(uint32_t increment, uint16_t timbre, uint16_t color);
  void Trigger();
  void Render(int16_t* output, size_t size);
 private:
  uint32_t phase_[5];
  uint32_t increment_[5];
  uint32_t base_increment_;
  uint16_t gain_[5];
  uint16_t timbre_;
  uint16_t color_;
  int32_t envelope_;
  uint16_t decay_;
  uint16_t sustain_target_;
  uint16_t sustain_level_;
};

class Fmbs20Dsp {
 public:
  void Init();
  void SetPitch(uint32_t increment);
  void SetControls(uint16_t timbre, uint16_t color);
  void Trigger();
  void Render(int16_t* output, size_t size);
 private:
  uint32_t phase_[4];
  uint32_t increment_[4];
  uint32_t base_increment_;
  int32_t amplitude_envelope_;
  int32_t modulation_envelope_;
  int32_t click_envelope_;
  uint16_t amplitude_decay_;
  uint16_t modulation_decay_;
  uint16_t depth_;
  uint16_t timbre_;
  uint16_t sustain_target_;
  uint16_t sustain_level_;
};

}  // namespace braids

#endif  // BRAIDS_INHR_FMBS_20_DSP_H_
