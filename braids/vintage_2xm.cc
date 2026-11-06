#include "braids/vintage_2xm.h"

namespace braids {
namespace {

int16_t Clip16(int32_t value) {
  if (value > 32767) return 32767;
  if (value < -32768) return -32768;
  return static_cast<int16_t>(value);
}

int32_t ClampFilter(int32_t value) {
  if (value > 32767) return 32767;
  if (value < -32767) return -32767;
  return value;
}

}  // namespace

void Vintage2xmDsp::Init() {
  phase_a_ = phase_b_ = 0;
  increment_a_ = increment_b_ = 0;
  pulse_width_ = 32768;
  filter_coefficient_ = 4000;
  filter_morph_ = 0;
  low_pass_ = band_pass_ = 0;
}

void Vintage2xmDsp::SetPitch(uint32_t increment) {
  increment_a_ = increment;
  const uint32_t detune_q16 = 65000 +
      (static_cast<uint32_t>(pulse_width_ - 12000) * 900 >> 15);
  increment_b_ = static_cast<uint32_t>(
      static_cast<uint64_t>(increment) * detune_q16 >> 16);
}

void Vintage2xmDsp::SetControls(uint16_t timbre, uint16_t color) {
  if (timbre > 32767) timbre = 32767;
  if (color > 32767) color = 32767;
  pulse_width_ = 12000 + static_cast<uint16_t>(40000UL * timbre >> 15);
  filter_coefficient_ = 1000 + static_cast<uint16_t>(9000UL * color >> 15);
  filter_morph_ = color;
  SetPitch(increment_a_);
}

void Vintage2xmDsp::Render(int16_t* output, size_t size) {
  for (size_t sample = 0; sample < size; ++sample) {
    phase_a_ += increment_a_;
    phase_b_ += increment_b_;
    const int32_t saw = static_cast<int32_t>(phase_a_ >> 16) - 32768;
    const int32_t pulse = (phase_b_ >> 16) < pulse_width_ ? 32767 : -32768;
    const int32_t input = (saw + pulse) >> 2;
    const int32_t damped_bp = band_pass_ * 25000 >> 15;
    const int32_t high_pass = input - low_pass_ - damped_bp;
    band_pass_ = ClampFilter(band_pass_ +
        (high_pass * filter_coefficient_ >> 15));
    low_pass_ = ClampFilter(low_pass_ +
        (band_pass_ * filter_coefficient_ >> 15));
    const int32_t notch = input - band_pass_;
    const int32_t high = input - low_pass_ - band_pass_;
    const uint16_t morph = filter_morph_ < 16384
        ? filter_morph_ : static_cast<uint16_t>(filter_morph_ - 16384);
    const int32_t a = filter_morph_ < 16384 ? low_pass_ : notch;
    const int32_t b = filter_morph_ < 16384 ? notch : high;
    output[sample] = Clip16(a + ((b - a) * morph >> 14));
  }
}

}  // namespace braids
