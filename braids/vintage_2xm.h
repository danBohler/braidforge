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
  int16_t RenderCore();
#ifdef TRACE_DRIVE
  int32_t trace_prev_output_, trace_prev_input_, trace_prev_saturated_;
  uint32_t trace_frame_;
  uint8_t trace_events_;
#endif
  uint16_t drive_gain_q12_, drive_mix_, fold_mix_;
  int32_t output_dc_q8_;
  int32_t previous_drive_input_;
  int32_t previous_shaped_input_;
  uint32_t phase_a_;
  uint32_t phase_b_;
  uint32_t increment_a_;
  uint32_t increment_b_;
  uint16_t pulse_width_target_;
  int32_t pulse_width_q8_;
  uint16_t previous_width_;
  int32_t pending_saw_;
  int32_t pending_pulse_;
  int16_t output_prev_;
  bool output_second_pending_;
  int32_t filter_coefficient_q8_;
  uint16_t filter_coefficient_target_;
  int32_t filter_morph_q8_;
  uint16_t filter_morph_target_;
  int32_t low_pass_;
  int32_t band_pass_;
};

}  // namespace braids

#endif  // BRAIDS_VINTAGE_2XM_H_
