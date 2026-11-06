// Offline ZDRV variants. Deliberately absent from the firmware build.
#ifndef BRAIDS_PROTOTYPES_ZDRV_20_DSP_H_
#define BRAIDS_PROTOTYPES_ZDRV_20_DSP_H_

#include <stddef.h>
#include <stdint.h>

namespace braids_prototype {

enum Zdrv20Mode {
  kZdrvMirror,
  kZdrvPeakDrive,
  kZdrvIndustrialPhase
};

class Zdrv20Dsp {
 public:
  explicit Zdrv20Dsp(Zdrv20Mode mode);
  void Init();
  void SetPitch(int16_t pitch);  // Braids pitch units: MIDI note * 128.
  void SetControls(uint16_t timbre, uint16_t color);
  void Render(int16_t* output, size_t size);

 private:
  static uint32_t ComputePhaseIncrement(int16_t pitch);
  static int32_t Clamp16(int32_t sample);

  Zdrv20Mode mode_;
  uint32_t phase_;
  uint32_t modulator_phase_;
  uint32_t square_modulator_phase_;
  uint32_t modulator_phase_increment_;
  int32_t square_integrator_;
  int16_t previous_output_;
  int16_t pitch_;
  uint16_t timbre_;
  uint16_t color_target_;
  uint16_t color_current_;
  bool polarity_;
  bool have_controls_;
};

}  // namespace braids_prototype

#endif  // BRAIDS_PROTOTYPES_ZDRV_20_DSP_H_
