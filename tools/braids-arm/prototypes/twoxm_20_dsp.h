// Offline 2XM redesign candidates. Not part of the production build.
#ifndef BRAIDS_PROTOTYPE_2XM_20_DSP_H_
#define BRAIDS_PROTOTYPE_2XM_20_DSP_H_

#include <stddef.h>
#include <stdint.h>

namespace braids_prototype {

enum Twoxm20Mode { kVintageBalanced, kVintageAggressive };

class Twoxm20Dsp {
 public:
  explicit Twoxm20Dsp(Twoxm20Mode mode);
  void Init();
  void SetPitch(uint32_t phase_increment);
  void SetControls(uint16_t timbre, uint16_t color);
  void Render(int16_t* output, size_t size);

 private:
  static int16_t Clip(int32_t value);
  static int32_t ClampState(int32_t value);
  int16_t Drive(int32_t sample, uint16_t color) const;
  void UpdateTargets();

  uint32_t phase_a_;
  uint32_t phase_b_;
  uint32_t increment_a_;
  uint32_t increment_b_;
  uint32_t increment_b_target_;
  uint32_t base_increment_;
  uint16_t timbre_target_;
  uint16_t color_target_;
  int32_t timbre_current_;
  int32_t color_current_;
  uint16_t pwm_current_;
  uint16_t cutoff_current_;
  uint16_t cutoff_target_;
  int32_t low_pass_;
  int32_t band_pass_;
  Twoxm20Mode mode_;
};

}  // namespace braids_prototype

#endif  // BRAIDS_PROTOTYPE_2XM_20_DSP_H_
