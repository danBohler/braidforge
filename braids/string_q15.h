// Private fixed-point experiment based on Plaits String Engine (MIT, Emilie Gillet).
// Not a drop-in replacement. Three independent voices and a shared delay arena.
#ifndef BRAIDFORGE_STRING_Q15_H_
#define BRAIDFORGE_STRING_Q15_H_
#include <stddef.h>
#include <stdint.h>
namespace braidforge_private {
class StringQ15 {
 public:
  enum { kVoices = 3, kMain = 1024, kStretch = 256,
         kDelayWords = kVoices * (kMain + kStretch) };
  void Init(int16_t* delay);
  void SetControls(uint16_t structure, uint16_t timbre, uint16_t morph);
  void Trigger(uint32_t period_q8_48k);
  void SetPitch(uint32_t period_q8_48k);
  void Render96(int16_t* output, size_t size);
 private:
  struct Voice {
    uint16_t main_write, stretch_write;
    uint32_t period_q8, main_delay_q8;
    uint16_t stretch_delay_q8, noise_left, feedback_gain, damping_alpha;
    uint16_t excitation_alpha;
    int16_t pitch_sample, previous_sample, allpass_gain, excitation_now;
    int32_t excitation_lp, damping_lp, dc_x, dc_y, curved;
  };
  __attribute__((always_inline)) static int16_t Clip(int32_t value);
  static int32_t MulQ15(int32_t x, int32_t y);
  __attribute__((always_inline)) static int16_t ReadMain(const int16_t* line, uint16_t write, uint32_t delay_q8);
  __attribute__((always_inline)) static int16_t ReadStretch(const int16_t* line, uint16_t write, uint16_t delay_q8);
  void ConfigureVoice(Voice* voice, uint32_t period_q8);
  int16_t StepExcitations();
  void StepStrings();
  struct Resonator {
    int32_t y1, y2;
    int32_t a1_q20, a2_q20;
    int16_t input_scale_q15;
  };
  void ConfigureResonators(uint32_t period_q8);
  __attribute__((always_inline)) int16_t ProcessResonators(int16_t excitation_sample);
  int16_t* delay_;
  Voice voice_[kVoices];
  uint32_t rng_;
  uint32_t current_period_q8_;
  uint16_t brightness_, damping_, structure_;
  uint16_t excitation_alpha_, feedback_loss_per_sample_, damping_scale_;
  uint8_t active_, half_;
  int16_t last_internal_, next_internal_;
  int16_t last_string_, last_excitation_;
  int16_t string_dry_, last_wet_, next_wet_;
  Resonator resonators_[2];
  uint16_t resonator_timbre_, resonator_color_, resonator_timbre_latched_;
  uint16_t fold_amount_, low_timbre_gain_q12_;
  uint16_t body_gain_q12_;
  uint16_t resonator_upper_weight_, resonator_drive_q12_;
};
}  // namespace braidforge_private
#endif
