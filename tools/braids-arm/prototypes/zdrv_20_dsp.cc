// Offline adaptation of DigitalOscillator::RenderDigitalFilter's ZDRV path.
// kZdrvMirror is intentionally sample-identical to the production branch for
// zero sync input; the host renderer checks that on every rendered block.
#include "tools/braids-arm/prototypes/zdrv_20_dsp.h"

#include "braids/resources.h"
#include "stmlib/utils/dsp.h"

namespace braids_prototype {
namespace {

const uint16_t kPitchTableStart = 128 * 128;
const uint16_t kOctave = 12 * 128;

uint16_t SlewColor(uint16_t current, uint16_t target) {
  const int32_t difference = static_cast<int32_t>(target) - current;
  int32_t step = difference / 4;
  if (step == 0 && difference != 0) step = difference > 0 ? 1 : -1;
  return static_cast<uint16_t>(static_cast<int32_t>(current) + step);
}

}  // namespace

Zdrv20Dsp::Zdrv20Dsp(Zdrv20Mode mode) : mode_(mode) { Init(); }

void Zdrv20Dsp::Init() {
  phase_ = 0;
  modulator_phase_ = 0;
  square_modulator_phase_ = 0;
  modulator_phase_increment_ = 0;
  square_integrator_ = 0;
  previous_output_ = 0;
  pitch_ = 60 * 128;
  timbre_ = 16384;
  color_target_ = 16384;
  color_current_ = 16384;
  polarity_ = false;
  have_controls_ = false;
}

void Zdrv20Dsp::SetPitch(int16_t pitch) { pitch_ = pitch; }

void Zdrv20Dsp::SetControls(uint16_t timbre, uint16_t color) {
  timbre_ = timbre > 32767 ? 32767 : timbre;
  color_target_ = color > 32767 ? 32767 : color;
  if (!have_controls_) {
    color_current_ = color_target_;
    have_controls_ = true;
  }
}

uint32_t Zdrv20Dsp::ComputePhaseIncrement(int16_t midi_pitch) {
  if (midi_pitch >= kPitchTableStart) midi_pitch = kPitchTableStart - 1;
  int32_t ref_pitch = midi_pitch - kPitchTableStart;
  size_t num_shifts = 0;
  while (ref_pitch < 0) {
    ref_pitch += kOctave;
    ++num_shifts;
  }
  const uint32_t a = braids::lut_oscillator_increments[ref_pitch >> 4];
  const uint32_t b = braids::lut_oscillator_increments[(ref_pitch >> 4) + 1];
  uint32_t phase_increment = a +
      (static_cast<int32_t>(b - a) * (ref_pitch & 0xf) >> 4);
  phase_increment >>= num_shifts;
  return phase_increment;
}

int32_t Zdrv20Dsp::Clamp16(int32_t sample) {
  if (sample < -32767) return -32767;
  if (sample > 32767) return 32767;
  return sample;
}

void Zdrv20Dsp::Render(int16_t* output, size_t size) {
  if (size == 0) return;
  const uint16_t color = mode_ == kZdrvMirror ? color_target_ :
      (color_current_ = SlewColor(color_current_, color_target_));
  const int32_t shifted_pitch = pitch_ +
      ((static_cast<int32_t>(timbre_) - 16384) >> 2);
  const int32_t bounded_pitch = shifted_pitch > 16383 ? 16383 : shifted_pitch;
  const uint32_t phase_increment = ComputePhaseIncrement(pitch_);
  const uint32_t target_increment = ComputePhaseIncrement(
      static_cast<int16_t>(bounded_pitch));
  uint32_t modulator_phase_increment_increment =
      modulator_phase_increment_ < target_increment
      ? (target_increment - modulator_phase_increment_) / size
      : ~((modulator_phase_increment_ - target_increment) / size);
  uint32_t modulator_phase_increment = modulator_phase_increment_;
  uint32_t modulator_phase = modulator_phase_;
  uint32_t square_modulator_phase = square_modulator_phase_;
  int32_t square_integrator = square_integrator_;

  for (size_t i = 0; i < size; ++i) {
    phase_ += phase_increment;
    modulator_phase_increment += modulator_phase_increment_increment;
    modulator_phase += modulator_phase_increment;
    const uint16_t integrator_gain = modulator_phase_increment >> 14;
    square_modulator_phase += modulator_phase_increment;
    if (phase_ < phase_increment) modulator_phase = 0x80000000u;
    if ((phase_ << 1) < (phase_increment << 1)) {
      polarity_ = !polarity_;
      square_modulator_phase = 0x80000000u;
    }

    uint32_t carrier_phase = modulator_phase;
    uint16_t balance;
    int32_t resonance;
    int32_t drive;
    int32_t knee;

    if (mode_ == kZdrvMirror) {
      // The original ZDRV branch, including its COLOR coupling.
      const int32_t warp = square_integrator * (color >> 8);
      carrier_phase += static_cast<uint32_t>(warp) * 32u;
      balance = 8192 + (static_cast<uint32_t>(color) * 3 >> 1);
      resonance = 16384 + color;
      drive = 32768 + (static_cast<int32_t>(color) * 3 >> 2);
      knee = 32767 - (color >> 2);
    } else if (mode_ == kZdrvPeakDrive) {
      // First half: move decisively toward a resonant square peak. Second
      // half: return some carrier as phase warp and saturation grow.
      balance = color <= 16384
          ? 8192 + (static_cast<uint32_t>(color) * 2)
          : 40960 - (color - 16384);
      resonance = 16384 + color;
      const uint32_t warp_color =
          static_cast<uint32_t>(color) * color >> 15;
      const int32_t warp = square_integrator * (warp_color >> 8);
      carrier_phase += static_cast<uint32_t>(warp) * 32u;
      drive = 32768 + (static_cast<int32_t>(color) >> 1);
      knee = 32767 - (color >> 2);
    } else {
      // A periodic cubic-like phase bend adds sidebands around the TIMBRE
      // peak without another oscillator or a broadband distortion stage.
      const int32_t warp = square_integrator * (color >> 8);
      carrier_phase += static_cast<uint32_t>(warp) * 24u;
      const int32_t centered = static_cast<int32_t>(modulator_phase >> 16) - 32768;
      const int32_t absolute = centered < 0 ? -centered : centered;
      const int32_t bend_q16 =
          centered * (32768 - absolute) >> 15;
      const int32_t depth = color <= 16384
          ? static_cast<int32_t>(color) * 2
          : 32768 + (color - 16384);
      const int32_t phase_bend_q16 = bend_q16 * depth >> 15;
      carrier_phase += static_cast<uint32_t>(phase_bend_q16) * 65536u;
      balance = color <= 16384
          ? 8192 + (static_cast<uint32_t>(color) * 3 >> 1)
          : 32768 - ((color - 16384) >> 1);
      resonance = 16384 + color;
      drive = 32768 + (static_cast<int32_t>(color) >> 1);
      knee = 32767 - (color >> 2);
    }

    const int32_t carrier = stmlib::Interpolate824(braids::wav_sine, carrier_phase);
    const int32_t square_carrier =
        stmlib::Interpolate824(braids::wav_sine, square_modulator_phase);
    const uint16_t saw = ~(phase_ >> 16);
    const uint16_t double_saw = ~(phase_ >> 15);
    int32_t pulse = (square_carrier * double_saw) >> 16;
    if (polarity_) pulse = -pulse;
    square_integrator += (pulse * integrator_gain) >> 16;
    square_integrator = Clamp16(square_integrator);

    const int16_t saw_tri_signal = static_cast<int32_t>(
        static_cast<uint32_t>(saw) * static_cast<uint32_t>(carrier + 32768)
        >> 16) - 32768;
    int32_t square_signal =
        (pulse + (square_integrator * resonance >> 15)) >> 1;
    if (mode_ != kZdrvMirror) square_signal = Clamp16(square_signal);
    int32_t sample = stmlib::Mix(saw_tri_signal,
        static_cast<int16_t>(square_signal), balance);
    const int32_t driven = sample * drive >> 15;
    int32_t magnitude = driven < 0 ? -driven : driven;
    if (magnitude > knee) magnitude = knee + ((magnitude - knee) >> 2);
    if (magnitude > 32767) magnitude = 32767;
    sample = driven < 0 ? -magnitude : magnitude;
    sample = (sample + previous_output_) >> 1;
    previous_output_ = static_cast<int16_t>(sample);
    output[i] = static_cast<int16_t>(sample);
  }
  modulator_phase_ = modulator_phase;
  square_modulator_phase_ = square_modulator_phase;
  square_integrator_ = square_integrator;
  modulator_phase_increment_ = modulator_phase_increment;
}

}  // namespace braids_prototype
