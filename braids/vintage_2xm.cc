#include "vintage_2xm.h"
#include "braids/resources.h"
#ifdef TRACE_DRIVE
#include <cstdio>
#endif

namespace braids {
namespace {
inline int16_t Clip16(int32_t v) {
#if defined(__arm__) && defined(__thumb__)
  int32_t clipped;
  __asm__("ssat %0, #16, %1" : "=r"(clipped) : "r"(v));
  return static_cast<int16_t>(clipped);
#else
  if (v > 32767) return 32767;
  if (v < -32768) return -32768;
  return static_cast<int16_t>(v);
#endif
}
inline __attribute__((always_inline)) int32_t ClampFilter(int32_t v) {
#if defined(__arm__) && defined(__thumb__)
  int32_t clipped;
  __asm__("ssat %0, #16, %1" : "=r"(clipped) : "r"(v));
  return clipped == -32768 ? -32767 : clipped;
#else
  if (v > 32767) return 32767;
  if (v < -32767) return -32767;
  return v;
#endif
}
inline __attribute__((always_inline)) uint16_t Slew(uint16_t now, uint16_t target, uint8_t shift) {
  if (now == target) return now;
  if (now < target) {
    const uint16_t step = (target - now) >> shift;
    return now + (step ? step : 1);
  }
  const uint16_t step = (now - target) >> shift;
  return now - (step ? step : 1);
}
// The division runs only when an oscillator edge crosses a sample.
inline uint32_t EdgeFraction(uint32_t distance, uint32_t increment) {
  const uint32_t highest_bit = 31U - __builtin_clz(increment);
  const uint32_t shift = highest_bit > 15U ? highest_bit - 15U : 0U;
  uint32_t ratio = ((distance >> shift) << 15) / (increment >> shift);
  return ratio > 32768U ? 32768U : ratio;
}
inline void ApplyEdgeBlep(int32_t* previous, int32_t* next,
                          uint32_t distance, uint32_t increment,
                          int32_t step_sign) {
  if (!increment) return;
  const int32_t t = EdgeFraction(distance, increment);
  const int32_t before = 32768 - t;
  *previous += step_sign * ((before * before) >> 15);
  *next -= step_sign * ((t * t) >> 15);
}
// Fixed-point approximation of tanh(2x) / 2. It keeps unity slope around
// zero and approaches half scale at the rails, matching the existing Braids
// moderate-overdrive curve without a per-sample table interpolation.
inline __attribute__((always_inline)) int32_t FastDrive(int32_t x) {
  const int32_t magnitude = x < 0 ? -x : x;
  return x - ((x * magnitude) >> 16);
}
}  // namespace

void Vintage2xmDsp::Init() {
#ifdef TRACE_DRIVE
  trace_prev_output_=trace_prev_input_=trace_prev_saturated_=0;
  trace_frame_=trace_events_=0;
#endif
  drive_gain_q12_ = 4096; drive_mix_ = fold_mix_ = 0;
  output_dc_q8_ = 0;
  previous_drive_input_ = previous_shaped_input_ = 0;
  phase_a_ = phase_b_ = 0;
  increment_a_ = increment_b_ = 0;
  pulse_width_target_ = previous_width_ = 32768;
  pulse_width_q8_ = 32768L << 8;
  pending_saw_ = -32768;
  pending_pulse_ = 32767;
  output_prev_ = 0;
  output_second_pending_ = false;
  // A 48 kHz state-variable filter needs a larger coefficient for the same
  // approximate cutoff as the 96 kHz reference.
  filter_coefficient_target_ = 4000 * 2 - (4000L * 4000 >> 16);
  filter_coefficient_q8_ = static_cast<int32_t>(filter_coefficient_target_) << 8;
  filter_morph_q8_ = filter_morph_target_ = 0;
  low_pass_ = band_pass_ = 0;
}
void Vintage2xmDsp::SetPitch(uint32_t increment) {
  // Two output samples are reconstructed from each 48 kHz DSP sample.
  increment_a_ = increment < 0x40000000UL ? increment << 1 : 0x7fffffffUL;
  const uint32_t detune_q16 = 65000 +
      (static_cast<uint32_t>(pulse_width_target_ - 12000) * 900 >> 15);
  const uint32_t detuned = static_cast<uint32_t>(
      static_cast<uint64_t>(increment_a_) * detune_q16 >> 16);
  increment_b_ = detuned < 0x80000000UL ? detuned : 0x7fffffffUL;
}
void Vintage2xmDsp::SetControls(uint16_t timbre, uint16_t color) {
  if (timbre > 32767) timbre = 32767;
  if (color > 32767) color = 32767;
  pulse_width_target_ = 12000 + static_cast<uint16_t>(40000UL * timbre >> 15);
  const uint32_t coefficient_96k = 1000 + (9000UL * color >> 15);
  filter_coefficient_target_ = 2 * coefficient_96k -
      (coefficient_96k * coefficient_96k >> 16);
  filter_morph_target_ = color;
  // TIMBRE retains D's PWM/detune and adds a smooth post-25% drive path.
  const uint32_t excess = timbre > 8192u ? timbre - 8192u : 0u;
  // Exact over 0..32767: 12288 / 24575 differs from 1/2 only at max.
  const uint16_t gain_target = static_cast<uint16_t>(
      4096u + (excess >> 1) + (excess == 24575u));
  const uint16_t drive_target = static_cast<uint16_t>(Clip16(excess * 2u));
  const uint32_t fold_excess = timbre > 19660u ? timbre - 19660u : 0u;
  // Exact over the control range: 16384/13107 is 5/4 plus one final LSB.
  const uint16_t fold_target = static_cast<uint16_t>(
      ((fold_excess * 5u) >> 2) + (fold_excess == 13107u));
  drive_gain_q12_ = Slew(drive_gain_q12_, gain_target, 2);
  drive_mix_ = Slew(drive_mix_, drive_target, 2);
  fold_mix_ = Slew(fold_mix_, fold_target, 2);
  // The caller sets the pitch after controls, so detune is calculated once.
}
int16_t Vintage2xmDsp::RenderCore() {
  // These Q8 poles reproduce the old 96 kHz control slew at half the rate.
  filter_coefficient_q8_ +=
      ((static_cast<int32_t>(filter_coefficient_target_) << 8) -
       filter_coefficient_q8_) >> 4;
  filter_morph_q8_ +=
      ((static_cast<int32_t>(filter_morph_target_) << 8) -
       filter_morph_q8_) >> 4;
  pulse_width_q8_ +=
      ((static_cast<int32_t>(pulse_width_target_) << 8) -
       pulse_width_q8_) >> 4;
  const uint16_t coefficient = filter_coefficient_q8_ >> 8;
  const uint16_t morph = filter_morph_q8_ >> 8;
  const uint16_t width = pulse_width_q8_ >> 8;

  const uint32_t old_a = phase_a_;
  const uint32_t old_b = phase_b_;
  phase_a_ += increment_a_;
  phase_b_ += increment_b_;
  int32_t saw = pending_saw_;
  pending_saw_ = static_cast<int32_t>(phase_a_ >> 16) - 32768;
  if (increment_a_ && phase_a_ < old_a) {
    ApplyEdgeBlep(&saw, &pending_saw_, 0U - old_a, increment_a_, -1);
  }

  int32_t pulse = pending_pulse_;
  const uint32_t threshold = static_cast<uint32_t>(width) << 16;
  const bool was_high = old_b < (static_cast<uint32_t>(previous_width_) << 16);
  const bool is_high = phase_b_ < threshold;
  pending_pulse_ = is_high ? 32767 : -32768;
  bool crossed = false;
  if (increment_b_ && phase_b_ < old_b) {
    ApplyEdgeBlep(&pulse, &pending_pulse_, 0U - old_b, increment_b_, 1);
    crossed = true;
  }
  const uint32_t distance_to_fall = threshold - old_b;
  if (distance_to_fall && distance_to_fall <= increment_b_) {
    ApplyEdgeBlep(&pulse, &pending_pulse_, distance_to_fall, increment_b_, -1);
    crossed = true;
  }
  if (!crossed && was_high != is_high && increment_b_) {
    // A fast PWM movement can itself cross the current phase.
    ApplyEdgeBlep(&pulse, &pending_pulse_, increment_b_ >> 1,
                  increment_b_, is_high ? 1 : -1);
  }
  const int32_t old_width = previous_width_;
  previous_width_ = width;
  const int32_t input = (Clip16(saw) + Clip16(pulse) -
                         (old_width - 32768)) >> 2;

  // The original string of effects is retained at the internal sample rate.
  const int32_t drive_input = (input + previous_drive_input_) >> 1;
  previous_drive_input_ = input;
  int32_t filter_input = input;
  if (drive_mix_) {
    const int32_t driven = Clip16((drive_input * drive_gain_q12_) >> 12);
    const int32_t saturated = FastDrive(driven);
    filter_input += ((saturated - filter_input) * drive_mix_) >> 15;
    if (fold_mix_) {
      const uint16_t index = static_cast<uint16_t>(
          Clip16(filter_input * 2) + 32768);
      const int32_t folded = ws_tri_fold[index >> 8] >> 1;
      filter_input += ((folded - filter_input) * fold_mix_) >> 15;
    }
  }
  const int32_t shaped_input = filter_input;
  if (drive_mix_) filter_input =
      (shaped_input + previous_shaped_input_) >> 1;
  previous_shaped_input_ = shaped_input;

  const int32_t damping = 26800 - (static_cast<int32_t>(morph) * 7000 >> 15);
  const int32_t high_pass = filter_input - low_pass_ -
      (band_pass_ * damping >> 15);
  band_pass_ = ClampFilter(band_pass_ + (high_pass * coefficient >> 15));
  low_pass_ = ClampFilter(low_pass_ + (band_pass_ * coefficient >> 15));
  int32_t filtered;
  int32_t body_weight = 0;
  if (morph < 16384) {
    filtered = low_pass_ + ((high_pass * morph) >> 14);
  } else {
    const int32_t upper = morph - 16384;
    filtered = low_pass_ + high_pass + (((-low_pass_) * upper) >> 14);
    body_weight = upper >> 1;
  }
  int32_t result = Clip16(filtered +
      (((filter_input - filtered) * body_weight) >> 15));
  output_dc_q8_ += ((result * 256) - output_dc_q8_) >> 12;
  if (drive_mix_) result = Clip16(result - (output_dc_q8_ >> 8));
  return static_cast<int16_t>(result);
}

void Vintage2xmDsp::Render(int16_t* output, size_t size) {
  if (output_second_pending_ && size) {
    *output++ = output_prev_;
    output_second_pending_ = false;
    --size;
  }
  while (size >= 2) {
    const int16_t current = RenderCore();
    *output++ = (static_cast<int32_t>(output_prev_) + current) >> 1;
    *output++ = current;
    output_prev_ = current;
    size -= 2;
  }
  if (size) {
    const int16_t current = RenderCore();
    *output = (static_cast<int32_t>(output_prev_) + current) >> 1;
    output_prev_ = current;
    output_second_pending_ = true;
  }
}
}  // namespace braids
