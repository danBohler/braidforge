#ifndef BRAIDS_VINTAGE_2XM_H_
#define BRAIDS_VINTAGE_2XM_H_

#include <stddef.h>
#include <stdint.h>

namespace braids {

// Compact two-oscillator / multimode-filter voice from the offline prototype.
class Vintage2xmDsp {
 public:
  void Init();
  void SetPitch(uint32_t increment);
  void SetControls(uint16_t timbre, uint16_t color);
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
};

}  // namespace braids

#endif  // BRAIDS_VINTAGE_2XM_H_
