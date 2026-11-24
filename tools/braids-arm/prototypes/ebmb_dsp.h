// Offline EBM bass prototypes. Not part of the firmware build.
#ifndef BRAIDS_PROTOTYPE_EBMB_DSP_H_
#define BRAIDS_PROTOTYPE_EBMB_DSP_H_

#include <stddef.h>
#include <stdint.h>

namespace braids_prototype {

enum EbmbMode { kSolidEbm, kCmiBass, kIndustrialBass };

class EbmbDsp {
 public:
  explicit EbmbDsp(EbmbMode mode);
  void SetMode(EbmbMode mode) { mode_ = mode; }
  void Init();
  void Configure(uint32_t phase_increment, uint16_t timbre, uint16_t color);
  void SetPitch(uint32_t phase_increment);
  void SetControls(uint16_t timbre, uint16_t color);
  void Trigger();
  void Render(int16_t* output, size_t size);

 private:
  static int16_t Sine(uint32_t phase);
  static int16_t Table(const int16_t* table, uint32_t phase);
  static int16_t Clip(int32_t value);
  int16_t Shape(int32_t value) const;

  uint32_t phase_[4];
  uint32_t increment_[4];
  uint32_t base_increment_;
  uint32_t attack_phase_;
  uint32_t attack_increment_;
  uint16_t timbre_;
  uint16_t color_;
  uint16_t attack_envelope_;
  uint16_t feedback_;
  int16_t held_sample_;
  uint32_t pcm_phase_;
  EbmbMode mode_;
};

}  // namespace braids_prototype

#endif  // BRAIDS_PROTOTYPE_EBMB_DSP_H_
