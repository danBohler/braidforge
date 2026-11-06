// Offline exploration only. Not included by the Braids application makefile.
#ifndef BRAIDS_EXPERIMENTAL_DSP_H_
#define BRAIDS_EXPERIMENTAL_DSP_H_

#include <stddef.h>
#include <stdint.h>

namespace braids_prototype {

// Inputs are the same 0..32767 control range as a Braids snapshot. Pitch is
// supplied as a 32-bit phase increment at 96 kHz. No heap or per-sample math
// library calls are used in these DSP classes.
class InhrDsp {
 public:
  void Init();
  void SetPitch(uint32_t increment);
  void SetControls(uint16_t timbre, uint16_t color);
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
};

class FmbsDsp {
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
};

class Vintage2xmDsp {
 public:
  void Init();
  void SetPitch(uint32_t increment);
  void SetControls(uint16_t timbre, uint16_t color);
  void SetHardSync(bool enabled) { hard_sync_ = enabled; }
  void Render(int16_t* output, size_t size);
 private:
  uint32_t phase_a_;
  uint32_t phase_b_;
  uint32_t increment_a_;
  uint32_t increment_b_;
  uint16_t pulse_width_;
  uint16_t filter_coefficient_;
  uint16_t filter_morph_;
  int32_t low_pass_;
  int32_t band_pass_;
  bool hard_sync_;
};

}  // namespace braids_prototype

#endif  // BRAIDS_EXPERIMENTAL_DSP_H_
