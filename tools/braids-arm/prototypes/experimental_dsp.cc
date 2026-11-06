#include "tools/braids-arm/prototypes/experimental_dsp.h"

#include "braids/resources.h"  // Reuse the sine table already linked by Braids.

namespace braids_prototype {
namespace {

int16_t Clip16(int32_t value) {
  if (value > 32767) return 32767;
  if (value < -32768) return -32768;
  return static_cast<int16_t>(value);
}

int32_t ClampState(int32_t value) {
  if (value > 32767) return 32767;
  if (value < -32767) return -32767;
  return value;
}

int16_t Sine(uint32_t phase) {
  const uint8_t index = static_cast<uint8_t>(phase >> 24);
  const uint16_t fraction = static_cast<uint16_t>(phase >> 8);
  const int32_t a = braids::wav_sine[index];
  const int32_t b = braids::wav_sine[index + 1];
  return static_cast<int16_t>(a + ((b - a) * fraction >> 16));
}

uint32_t ScaledIncrement(uint32_t base, uint32_t ratio_q12) {
  const uint64_t scaled = static_cast<uint64_t>(base) * ratio_q12 >> 12;
  return scaled >= 0x80000000ULL ? 0x80000000UL
                                  : static_cast<uint32_t>(scaled);
}

}  // namespace

void InhrDsp::Init() {
  for (uint8_t i = 0; i < 5; ++i) {
    phase_[i] = 0;
    increment_[i] = 0;
    gain_[i] = 0;
  }
  base_increment_ = 0;
  timbre_ = 0;
  color_ = 0;
  envelope_ = 0;
  decay_ = 32745;
}

void InhrDsp::SetPitch(uint32_t increment) {
  base_increment_ = increment;
  SetControls(timbre_, color_);
}

void InhrDsp::SetControls(uint16_t timbre, uint16_t color) {
  timbre_ = timbre > 32767 ? 32767 : timbre;
  color_ = color > 32767 ? 32767 : color;
  // Q12 ratios morph from harmonics to a metallic, noninteger spectrum.
  static const uint16_t kHarmonic[5] = { 4096, 8192, 12288, 16384, 20480 };
  static const uint16_t kMetal[5] = { 4096, 6000, 9700, 13700, 19700 };
  static const uint16_t kGain[5] = { 10500, 7000, 5200, 3500, 2300 };
  for (uint8_t i = 0; i < 5; ++i) {
    const int32_t ratio = kHarmonic[i] +
        ((static_cast<int32_t>(kMetal[i]) - kHarmonic[i]) * timbre_ >> 15);
    increment_[i] = ScaledIncrement(base_increment_, ratio);
    gain_[i] = i == 0 ? kGain[i] :
        static_cast<uint16_t>(kGain[i] * (8192UL + color_) >> 15);
  }
  decay_ = 32745 + static_cast<uint16_t>(22UL * color_ >> 15);
}

void InhrDsp::Trigger() {
  for (uint8_t i = 0; i < 5; ++i) phase_[i] = 0;
  envelope_ = 32767;
}

void InhrDsp::Render(int16_t* output, size_t size) {
  for (size_t sample = 0; sample < size; ++sample) {
    int32_t mixed = 0;
    for (uint8_t i = 0; i < 5; ++i) {
      if (increment_[i] >= 0x80000000UL) continue;  // Avoid aliased partials.
      phase_[i] += increment_[i];
      mixed += static_cast<int32_t>(Sine(phase_[i])) * gain_[i] >> 15;
    }
    output[sample] = Clip16(mixed * envelope_ >> 15);
    envelope_ = envelope_ * decay_ >> 15;
  }
}

void FmbsDsp::Init() {
  for (uint8_t i = 0; i < 4; ++i) {
    phase_[i] = 0;
    increment_[i] = 0;
  }
  base_increment_ = 0;
  amplitude_envelope_ = 0;
  modulation_envelope_ = 0;
  click_envelope_ = 0;
  amplitude_decay_ = 32760;
  modulation_decay_ = 32740;
  depth_ = 16000;
  timbre_ = 16384;
}

void FmbsDsp::SetPitch(uint32_t increment) {
  base_increment_ = increment;
  increment_[0] = increment;               // Carrier.
  increment_[1] = ScaledIncrement(increment, 4096 +
      (static_cast<uint32_t>(timbre_) * 10240 >> 15));
  increment_[2] = ScaledIncrement(increment, 12288);  // Upper modulator.
  increment_[3] = ScaledIncrement(increment, 32768);  // Short attack.
}

void FmbsDsp::SetControls(uint16_t timbre, uint16_t color) {
  timbre_ = timbre > 32767 ? 32767 : timbre;
  if (color > 32767) color = 32767;
  depth_ = 4500 + static_cast<uint16_t>(24500UL * timbre_ >> 15);
  amplitude_decay_ = 32745 + static_cast<uint16_t>(22UL * color >> 15);
  modulation_decay_ = 32705 + static_cast<uint16_t>(58UL * color >> 15);
  SetPitch(base_increment_);
}

void FmbsDsp::Trigger() {
  for (uint8_t i = 0; i < 4; ++i) phase_[i] = 0;
  amplitude_envelope_ = 32767;
  modulation_envelope_ = 32767;
  click_envelope_ = 32767;
}

void FmbsDsp::Render(int16_t* output, size_t size) {
  for (size_t sample = 0; sample < size; ++sample) {
    for (uint8_t i = 0; i < 4; ++i) phase_[i] += increment_[i];
    const int32_t upper = Sine(phase_[2]);
    const int32_t upper_depth = upper * (depth_ >> 2) >> 15;
    const int32_t middle = Sine(
        phase_[1] + (static_cast<uint32_t>(upper_depth) << 15));
    int32_t modulation = middle * depth_ >> 15;
    modulation = modulation * modulation_envelope_ >> 15;
    const int32_t carrier = Sine(
        phase_[0] + (static_cast<uint32_t>(modulation) << 15));
    const int32_t body = carrier * amplitude_envelope_ >> 15;
    const int32_t click = Sine(phase_[3]) * click_envelope_ >> 19;
    // Fixed headroom for the simultaneous body and click; no compressor.
    output[sample] = Clip16((body + click) * 30000 >> 15);
    amplitude_envelope_ = amplitude_envelope_ * amplitude_decay_ >> 15;
    modulation_envelope_ = modulation_envelope_ * modulation_decay_ >> 15;
    click_envelope_ = click_envelope_ * 30000 >> 15;
  }
}

void Vintage2xmDsp::Init() {
  phase_a_ = 0;
  phase_b_ = 0;
  increment_a_ = 0;
  increment_b_ = 0;
  pulse_width_ = 32768;
  filter_coefficient_ = 4000;
  filter_morph_ = 0;
  low_pass_ = 0;
  band_pass_ = 0;
  hard_sync_ = false;
}

void Vintage2xmDsp::SetPitch(uint32_t increment) {
  increment_a_ = increment;
  // TIMBRE's previous detune setting is represented by pulse_width_.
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
  // Recalculate detune with the current base pitch without changing phase.
  const uint32_t base = increment_a_;
  SetPitch(base);
}

void Vintage2xmDsp::Render(int16_t* output, size_t size) {
  for (size_t sample = 0; sample < size; ++sample) {
    const uint32_t old_phase = phase_a_;
    phase_a_ += increment_a_;
    if (hard_sync_ && phase_a_ < old_phase) phase_b_ = 0;
    phase_b_ += increment_b_;
    const int32_t saw = static_cast<int32_t>(phase_a_ >> 16) - 32768;
    const int32_t pulse = (phase_b_ >> 16) < pulse_width_ ? 32767 : -32768;
    const int32_t input = (saw + pulse) >> 2;
    const int32_t damped_bp = band_pass_ * 25000 >> 15;
    const int32_t high_pass = input - low_pass_ - damped_bp;
    band_pass_ = ClampState(band_pass_ +
        (high_pass * filter_coefficient_ >> 15));
    low_pass_ = ClampState(low_pass_ +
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

}  // namespace braids_prototype
