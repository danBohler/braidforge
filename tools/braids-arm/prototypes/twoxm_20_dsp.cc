// Offline 2XM redesign candidates. Not part of the production build.
#include "tools/braids-arm/prototypes/twoxm_20_dsp.h"

namespace braids_prototype {
namespace {

const int32_t kControlMax = 32767;

int32_t ClampInt32(int32_t value, int32_t low, int32_t high) {
  if (value < low) return low;
  if (value > high) return high;
  return value;
}

uint16_t SmoothControl(uint16_t current, uint16_t target) {
  int32_t delta = static_cast<int32_t>(target) - current;
  int32_t step = delta / 32;
  if (step == 0 && delta != 0) step = delta > 0 ? 1 : -1;
  return static_cast<uint16_t>(static_cast<int32_t>(current) + step);
}

uint32_t SlewIncrement(uint32_t current, uint32_t target) {
  if (target > current) {
    uint32_t step = (target - current) >> 5;
    if (step == 0) step = 1;
    return current + step;
  }
  if (target < current) {
    uint32_t step = (current - target) >> 5;
    if (step == 0) step = 1;
    return current - step;
  }
  return current;
}

}  // namespace

Twoxm20Dsp::Twoxm20Dsp(Twoxm20Mode mode) : mode_(mode) {
  Init();
}

void Twoxm20Dsp::Init() {
  phase_a_ = 0;
  phase_b_ = 0;
  increment_a_ = 0;
  increment_b_ = 0;
  increment_b_target_ = 0;
  base_increment_ = 0;
  timbre_target_ = 16384;
  color_target_ = 16384;
  timbre_current_ = 16384;
  color_current_ = 16384;
  pwm_current_ = 32768;
  cutoff_current_ = 3500;
  cutoff_target_ = 3500;
  low_pass_ = 0;
  band_pass_ = 0;
}

void Twoxm20Dsp::SetPitch(uint32_t phase_increment) {
  base_increment_ = phase_increment;
  increment_a_ = phase_increment;
  UpdateTargets();
}

void Twoxm20Dsp::SetControls(uint16_t timbre, uint16_t color) {
  timbre_target_ = timbre > kControlMax ? kControlMax : timbre;
  color_target_ = color > kControlMax ? kControlMax : color;
  UpdateTargets();
}

void Twoxm20Dsp::UpdateTargets() {
  // The controls are intentionally nonlinear: the useful PWM region is spread
  // across the knob, while detune grows gently enough to remain musical.
  const uint32_t t = timbre_target_;
  const uint32_t t_curve = (t * t) >> 15;
  const int32_t signed_detune = static_cast<int32_t>(t_curve) - 16384;
  const int32_t detune_q15 = mode_ == kVintageAggressive
      ? 32768 + signed_detune * 3 / 100
      : 32768 + signed_detune * 2 / 100;
  const uint64_t detuned = static_cast<uint64_t>(base_increment_) *
      static_cast<uint32_t>(detune_q15);
  increment_b_target_ = static_cast<uint32_t>(detuned >> 15);

  // COLOR controls brightness/resonance, with modest key tracking. Filter
  // coefficients remain stable and are refreshed outside the sample loop.
  const uint32_t c = color_target_;
  const uint32_t c_curve = (c * c) >> 15;
  uint32_t cutoff = 1300 + (c_curve * 6600 >> 15);
  const uint32_t tracking = base_increment_ / 6500;
  cutoff += tracking > 1800 ? 1800 : tracking;
  if (mode_ == kVintageAggressive) {
    cutoff += c * 1200 >> 15;
  }
  cutoff_target_ = static_cast<uint16_t>(cutoff > 10000 ? 10000 : cutoff);
}

int16_t Twoxm20Dsp::Clip(int32_t value) {
  return static_cast<int16_t>(ClampInt32(value, -32768, 32767));
}

int32_t Twoxm20Dsp::ClampState(int32_t value) {
  return ClampInt32(value, -65536, 65535);
}

int16_t Twoxm20Dsp::Drive(int32_t sample, uint16_t color) const {
  if (mode_ == kVintageBalanced) return Clip(sample);
  // B adds restrained, progressively stronger saturation. The rational curve
  // is bounded and does not invoke division or floating point per sample.
  const int32_t drive = 32768 + (static_cast<int32_t>(color) * 3 >> 1);
  int32_t driven = static_cast<int32_t>(
      static_cast<int64_t>(sample) * drive >> 15);
  driven = ClampInt32(driven, -65536, 65535);
  const int32_t x = driven >> 1;
  const int32_t x2 = x * x >> 15;
  const int32_t x3 = x2 * x >> 15;
  const int32_t shaped = (3 * x - x3) >> 1;
  // Leave measurable headroom for the brightest, highest-pitch cases.
  return Clip(shaped * 29491 >> 15);  // Q15 ~= 0.90.
}

void Twoxm20Dsp::Render(int16_t* output, size_t size) {
  for (size_t i = 0; i < size; ++i) {
    const uint16_t timbre = static_cast<uint16_t>(timbre_current_);
    const uint16_t color = static_cast<uint16_t>(color_current_);
    timbre_current_ = SmoothControl(timbre, timbre_target_);
    color_current_ = SmoothControl(color, color_target_);
    pwm_current_ = static_cast<uint16_t>(
        7000 + (static_cast<uint32_t>(timbre) * 51000 >> 15));
    cutoff_current_ = SmoothControl(cutoff_current_, cutoff_target_);

    phase_a_ += increment_a_;
    increment_b_ = SlewIncrement(increment_b_, increment_b_target_);
    phase_b_ += increment_b_;
    const int32_t saw_a = static_cast<int32_t>(phase_a_ >> 16) - 32768;

    int32_t pulse;
    if (mode_ == kVintageAggressive) {
      // Mild phase modulation creates extra sidebands while retaining B's
      // average pitch. Modulation depth rises with TIMBRE, not COLOR level.
      const int32_t depth = static_cast<int32_t>(timbre) >> 2;
      const int32_t modulation_q15 = saw_a * depth >> 15;
      const int32_t phase_mod = modulation_q15 *
          static_cast<int32_t>(increment_b_ >> 16);
      const uint32_t modulated_phase = phase_b_ +
          static_cast<uint32_t>(phase_mod);
      pulse = (modulated_phase >> 16) < pwm_current_ ? 32767 : -32768;
    } else {
      pulse = (phase_b_ >> 16) < pwm_current_ ? 32767 : -32768;
    }

    const int32_t saw_b = static_cast<int32_t>(phase_b_ >> 16) - 32768;
    const int32_t oscillator = (saw_a * 3 + saw_b + pulse * 2) / 6;
    // A fixed low-frequency body path prevents high COLOR from removing the
    // root. Both variants retain enough headroom for the two oscillators.
    const int32_t body = (saw_a + saw_b) / 8;
    const int32_t input = (oscillator * 3) / 4 + body;

    const int32_t damped_bp = band_pass_ * 24576 >> 15;
    const int32_t high_pass = input - low_pass_ - damped_bp;
    band_pass_ = ClampState(band_pass_ +
        (high_pass * cutoff_current_ >> 15));
    low_pass_ = ClampState(low_pass_ +
        (band_pass_ * cutoff_current_ >> 15));

    const uint32_t c = color;
    const int32_t morph = c < 16384 ?
        static_cast<int32_t>(c) : static_cast<int32_t>(c - 16384);
    const int32_t filtered_a = c < 16384 ? low_pass_ : band_pass_;
    const int32_t filtered_b = c < 16384 ? band_pass_ : high_pass;
    const int32_t delta = filtered_b - filtered_a;
    const int32_t delta_high = delta >> 14;
    const int32_t delta_low = delta - delta_high * 16384;
    const int32_t filtered = filtered_a + delta_high * morph +
        (delta_low * morph >> 14);
    const int32_t mixed = (input * 3 + filtered * 5) >> 3;
    const int32_t with_body = (mixed * 3 + body * 2) / 5;
    output[i] = Drive(with_body, color);

  }
}

}  // namespace braids_prototype
