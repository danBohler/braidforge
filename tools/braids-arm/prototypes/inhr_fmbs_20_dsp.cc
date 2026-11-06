// Experimental control laws for INHR and FMBS. DSP sample loops mirror 07B7.2.
#include "tools/braids-arm/prototypes/inhr_fmbs_20_dsp.h"

#include "braids/resources.h"  // Reuse the sine table already linked by Braids.

namespace braids_prototype {
namespace {

int16_t Clip16(int32_t value) {
  if (value > 32767) return 32767;
  if (value < -32768) return -32768;
  return static_cast<int16_t>(value);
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

// One small gain step per 24-sample block avoids a sudden level jump when
// COLOR crosses the sustain range, without adding work to the sample loop.
uint16_t SlewSustain(uint16_t current, uint16_t target) {
  if (current < target) {
    current += (target - current + 15) >> 4;
  } else if (current > target) {
    current -= (current - target + 15) >> 4;
  }
  return current;
}

}  // namespace

void Inhr20Dsp::Init() {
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
  sustain_target_ = 0;
  sustain_level_ = 0;
}

void Inhr20Dsp::SetPitch(uint32_t increment) {
  base_increment_ = increment;
  SetControls(timbre_, color_);
}

void Inhr20Dsp::Configure(uint32_t increment, uint16_t timbre, uint16_t color) {
  base_increment_ = increment;
  SetControls(timbre, color);
}

void Inhr20Dsp::SetControls(uint16_t timbre, uint16_t color) {
  timbre_ = timbre > 32767 ? 32767 : timbre;
  color_ = color > 32767 ? 32767 : color;
  // Q12 ratios morph from harmonics to a metallic, noninteger spectrum.
  static const uint16_t kHarmonic[5] = { 4096, 8192, 12288, 16384, 20480 };
  static const uint16_t kMetal[5] = { 4096, 6000, 9700, 13700, 19700 };
  // Three nearly equal-energy partial mixes. Keep the fundamental fixed and
  // interpolate only at block setup, outside the sample loop.
  static const uint16_t kDark[5] = { 10500, 9500, 3700, 1800, 900 };
  static const uint16_t kHollow[5] = { 10500, 2500, 8500, 5500, 1900 };
  static const uint16_t kBright[5] = { 10500, 1000, 2000, 6500, 7800 };
  const uint16_t amount = color_ < 16384 ? color_ * 2 : (color_ - 16384) * 2;
  const uint16_t* lower = color_ < 16384 ? kDark : kHollow;
  const uint16_t* upper = color_ < 16384 ? kHollow : kBright;
  for (uint8_t i = 0; i < 5; ++i) {
    const int32_t ratio = kHarmonic[i] +
        ((static_cast<int32_t>(kMetal[i]) - kHarmonic[i]) * timbre_ >> 15);
    increment_[i] = ScaledIncrement(base_increment_, ratio);
    gain_[i] = lower[i] +
        ((static_cast<int32_t>(upper[i]) - lower[i]) * amount >> 15);
  }
  // Keep the original transition from transient to sustain, with a narrower
  // amplitude span so COLOR primarily reveals a different partial structure.
  decay_ = 32749 + static_cast<uint16_t>(16UL * color_ >> 15);
  sustain_target_ = color_ > 16384 ? (color_ - 16384) >> 1 : 0;
}

void Inhr20Dsp::Trigger() {
  for (uint8_t i = 0; i < 5; ++i) phase_[i] = 0;
  envelope_ = 32767;
}

void Inhr20Dsp::Render(int16_t* output, size_t size) {
  sustain_level_ = SlewSustain(sustain_level_, sustain_target_);
  for (size_t sample = 0; sample < size; ++sample) {
    int32_t mixed = 0;
    for (uint8_t i = 0; i < 5; ++i) {
      if (increment_[i] >= 0x80000000UL) continue;  // Avoid aliased partials.
      phase_[i] += increment_[i];
      mixed += static_cast<int32_t>(Sine(phase_[i])) * gain_[i] >> 15;
    }
    const int32_t level = envelope_ > sustain_level_
        ? envelope_ : sustain_level_;
    output[sample] = Clip16(mixed * level >> 15);
    envelope_ = envelope_ * decay_ >> 15;
  }
}

void Fmbs20Dsp::Init() {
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
  sustain_target_ = 0;
  sustain_level_ = 0;
}

void Fmbs20Dsp::SetPitch(uint32_t increment) {
  base_increment_ = increment;
  increment_[0] = increment;               // Carrier.
  // S curve preserves the original endpoints and midpoint, but separates the
  // quarter positions more clearly without changing the operator topology.
  const uint32_t shaped = timbre_ < 16384
      ? (static_cast<uint32_t>(timbre_) * timbre_ >> 14)
      : 32767UL -
        (static_cast<uint32_t>(32767 - timbre_) * (32767 - timbre_) >> 14);
  increment_[1] = ScaledIncrement(increment, 4096 +
      (shaped * 10240 >> 15));
  increment_[2] = ScaledIncrement(increment, 12288);  // Upper modulator.
  increment_[3] = ScaledIncrement(increment, 32768);  // Short attack.
}

void Fmbs20Dsp::SetControls(uint16_t timbre, uint16_t color) {
  timbre_ = timbre > 32767 ? 32767 : timbre;
  if (color > 32767) color = 32767;
  depth_ = 4500 + static_cast<uint16_t>(24500UL * timbre_ >> 15);
  amplitude_decay_ = 32749 + static_cast<uint16_t>(16UL * color >> 15);
  modulation_decay_ = 32705 + static_cast<uint16_t>(58UL * color >> 15);
  sustain_target_ = color > 16384 ? (color - 16384) >> 1 : 0;
  SetPitch(base_increment_);
}

void Fmbs20Dsp::Trigger() {
  for (uint8_t i = 0; i < 4; ++i) phase_[i] = 0;
  amplitude_envelope_ = 32767;
  modulation_envelope_ = 32767;
  click_envelope_ = 32767;
}

void Fmbs20Dsp::Render(int16_t* output, size_t size) {
  sustain_level_ = SlewSustain(sustain_level_, sustain_target_);
  for (size_t sample = 0; sample < size; ++sample) {
    for (uint8_t i = 0; i < 4; ++i) phase_[i] += increment_[i];
    const int32_t upper = Sine(phase_[2]);
    const int32_t upper_depth = upper * (depth_ >> 2) >> 15;
    const int32_t middle = Sine(
        phase_[1] + (static_cast<uint32_t>(upper_depth) << 15));
    int32_t modulation = middle * depth_ >> 15;
    const int32_t modulation_level =
        modulation_envelope_ > sustain_level_
            ? modulation_envelope_ : sustain_level_;
    modulation = modulation * modulation_level >> 15;
    const int32_t carrier = Sine(
        phase_[0] + (static_cast<uint32_t>(modulation) << 15));
    const int32_t amplitude_level =
        amplitude_envelope_ > sustain_level_
            ? amplitude_envelope_ : sustain_level_;
    const int32_t body = carrier * amplitude_level >> 15;
    const int32_t click = Sine(phase_[3]) * click_envelope_ >> 19;
    // Fixed headroom for the simultaneous body and click; no compressor.
    output[sample] = Clip16((body + click) * 30000 >> 15);
    amplitude_envelope_ = amplitude_envelope_ * amplitude_decay_ >> 15;
    modulation_envelope_ = modulation_envelope_ * modulation_decay_ >> 15;
    click_envelope_ = click_envelope_ * 30000 >> 15;
  }
}

}  // namespace braids
