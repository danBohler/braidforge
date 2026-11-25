#include "string_q15.h"
#include "braids/resources.h"
#include "stmlib/utils/dsp.h"
#include <string.h>
namespace braidforge_private {
// Q24 loss per period sample for 0.05..2.05 s perceptual decay.
static const uint16_t kDecayLoss[17] = {
  6991, 6046, 4302, 2905, 1997, 1425, 1055, 808, 636,
  512, 420, 351, 297, 255, 221, 193, 171
};
// 2*pi*2^(semitones/12), sampled every six semitones.
static const uint16_t kDampingScale[16] = {
  6, 9, 13, 18, 25, 36, 50, 71,
  101, 142, 201, 284, 402, 569, 804, 1137
};
// Plaits excitation cutoff: 4*f0*2^((b*(2-b)-0.5)*6), Q8 ratio.
static const uint16_t kExcitationRatioQ8[17] = {
  128, 212, 339, 526, 790, 1147, 1614, 2197, 2896,
  3696, 4565, 5458, 6317, 7078, 7677, 8060, 8192
};
inline int16_t StringQ15::Clip(int32_t x) {
#if defined(GCC_ARMCM3)
  int32_t saturated;
  __asm__ volatile ("ssat %0, #16, %1" : "=r"(saturated) : "r"(x));
  return static_cast<int16_t>(saturated);
#else
  if (x > 32767) return 32767;
  if (x < -32768) return -32768;
  return static_cast<int16_t>(x);
#endif
}
int32_t StringQ15::MulQ15(int32_t x, int32_t y) {
  return static_cast<int32_t>((static_cast<int64_t>(x) * y) >> 15);
}
namespace {
uint16_t SmoothControl(uint16_t current, uint16_t target) {
  const int32_t difference = static_cast<int32_t>(target) - current;
  int32_t step = difference / 4;
  if (difference && !step) step = difference > 0 ? 1 : -1;
  return static_cast<uint16_t>(static_cast<int32_t>(current) + step);
}
int16_t SineQ15(uint32_t phase_q16) {
  const uint32_t index = (phase_q16 >> 16) & 255u;
  const int32_t a = braids::wav_sine[index];
  const int32_t b = braids::wav_sine[index + 1];
  return static_cast<int16_t>(a +
      ((b - a) * static_cast<int32_t>(phase_q16 & 65535u) >> 16));
}
// Audio-path operands are bounded so their product fits signed 32 bits.
// Keep the wide MulQ15 for setup and resonator state calculations.
inline int32_t MulQ15Voice(int32_t x, int32_t y) {
  return (x * y) >> 15;
}
}
void StringQ15::ConfigureResonators(uint32_t period_q8) {
  if (!period_q8) return;
  uint32_t phase_q16 = (0xffffffffu / period_q8) << 1;
  const uint32_t ratio_q15 = 40960u +
      ((96666u * static_cast<uint64_t>(resonator_timbre_latched_)) >> 15);
  uint32_t upper_q16 = static_cast<uint32_t>(
      (static_cast<uint64_t>(phase_q16) * ratio_q15) >> 15);
  if (upper_q16 > (106u << 16)) upper_q16 = 106u << 16;
  const uint32_t phases[2] = {phase_q16, upper_q16};
  const uint32_t losses[2] = {
    2u * (240u - ((176u * resonator_color_) >> 15)),
    2u * (320u - ((224u * resonator_color_) >> 15))
  };
  for (uint8_t i = 0; i < 2; ++i) {
    Resonator& r = resonators_[i];
    const int32_t radius_q20 = (1 << 20) - losses[i];
    const int16_t cosine = SineQ15(phases[i] + (128u << 16));
    r.input_scale_q15 = SineQ15(phases[i] + (64u << 16));
    r.a1_q20 = static_cast<int32_t>(
        (static_cast<int64_t>(2) * radius_q20 * cosine) >> 15);
    r.a2_q20 = -static_cast<int32_t>(
        (static_cast<int64_t>(radius_q20) * radius_q20) >> 20);
  }
}
inline int16_t StringQ15::ProcessResonators(int16_t excitation_sample) {
  int32_t outputs[2];
  for (uint8_t i = 0; i < 2; ++i) {
    Resonator& r = resonators_[i];
    const int32_t excitation = ((static_cast<int32_t>(excitation_sample) *
        r.input_scale_q15) >> 9) * 12;
    int64_t next = ((static_cast<int64_t>(r.a1_q20) * r.y1) >> 20) +
        ((static_cast<int64_t>(r.a2_q20) * r.y2) >> 20) +
        excitation;
    const int32_t limit = 8192 << 16;
    if (next > limit) next = limit;
    if (next < -limit) next = -limit;
    r.y2 = r.y1;
    r.y1 = static_cast<int32_t>(next);
    outputs[i] = r.y1;
  }
  const uint32_t upper_weight = resonator_upper_weight_;
  const uint32_t lower_weight = 32768u - upper_weight;
  // Two Q2 modal samples keep the wet mix within signed 32-bit range.
  // This avoids two wide multiplies on every resonator update.
  const int32_t wet_q17 = (outputs[0] >> 14) * lower_weight +
      (outputs[1] >> 14) * upper_weight;
  const int32_t wet = wet_q17 >> 17;
  const uint32_t drive_q12 = resonator_drive_q12_;
  return Clip((wet * static_cast<int32_t>(drive_q12)) >> 12);
}
void StringQ15::Init(int16_t* delay) {
  delay_ = delay;
  memset(delay_, 0, kDelayWords * sizeof(*delay_));
  memset(voice_, 0, sizeof(voice_));
  rng_ = 0x51a17u;
  current_period_q8_ = 0;
  active_ = kVoices - 1;
  half_ = 0;
  last_internal_ = next_internal_ = 0;
  last_string_ = last_excitation_ = 0;
  string_dry_ = last_wet_ = next_wet_ = 0;
  memset(resonators_, 0, sizeof(resonators_));
  resonator_timbre_ = resonator_color_ = resonator_timbre_latched_ = 16384;
  resonator_upper_weight_ = 9830u + ((9830u * 16384u) >> 15);
  fold_amount_ = 0;
  low_timbre_gain_q12_ = 4096;
  body_gain_q12_ = 4096;
  SetControls(23592, 16384, 16384);
}
void StringQ15::SetControls(uint16_t structure, uint16_t timbre,
                            uint16_t morph) {
  if (structure > 32767) structure = 32767;
  if (timbre > 32767) timbre = 32767;
  if (morph > 32767) morph = 32767;
  // The ADC can move by a few Q15 steps even with a stationary knob. Avoid
  // rebuilding all three damping filters and the modal coefficients for
  // changes far below the audible control resolution.
  const int32_t timbre_delta =
      static_cast<int32_t>(timbre) - resonator_timbre_;
  const int32_t color_delta =
      static_cast<int32_t>(morph) - resonator_color_;
  if (structure == structure_ &&
      timbre_delta >= -8 && timbre_delta <= 8 &&
      color_delta >= -8 && color_delta <= 8) return;
  const uint16_t old_timbre = resonator_timbre_;
  const uint16_t old_color = resonator_color_;
  timbre = resonator_timbre_ = SmoothControl(old_timbre, timbre);
  morph = resonator_color_ = SmoothControl(old_color, morph);
  // Compensate for the lower resonator update rate without changing COLOR.
  resonator_drive_q12_ = static_cast<uint16_t>(
      (9u * (1024u + ((19456u * morph) >> 15))) >> 3);
  fold_amount_ = timbre > 21299u
      ? static_cast<uint16_t>(((timbre - 21299u) * 2925u) >> 11) : 0;
  low_timbre_gain_q12_ = timbre < 9830u
      ? static_cast<uint16_t>(4096u + (((9830u - timbre) * 13653u) >> 15))
      : 4096u;
  if (structure != structure_) {
    structure_ = structure;
    for (uint8_t i = 0; i < kVoices; ++i) {
      if (voice_[i].period_q8) ConfigureVoice(&voice_[i], voice_[i].period_q8);
    }
  }
  const uint16_t brightness = static_cast<uint16_t>(MulQ15(timbre, timbre));
  const bool damping_changed = brightness != brightness_ || morph != damping_;
  brightness_ = brightness;
  if (morph != damping_) {
    damping_ = morph;
    const uint32_t index = morph >> 11;
    const uint32_t fraction = morph & 2047u;
    // The string loop now runs at 24 kHz. Double the per-sample loss so
    // the loss per physical period remains the same as at 48 kHz.
    feedback_loss_per_sample_ = static_cast<uint16_t>(2u * (
        kDecayLoss[index] +
        ((static_cast<int32_t>(kDecayLoss[index + 1]) - kDecayLoss[index]) *
         fraction >> 11)));
    for (uint8_t i = 0; i < kVoices; ++i) {
      if (voice_[i].period_q8) {
        uint32_t loss = ((voice_[i].period_q8 >> 8) *
            feedback_loss_per_sample_) >> 9;
        if (loss > 32767u) loss = 32767u;
        voice_[i].feedback_gain = static_cast<uint16_t>(32767u - loss);
      }
    }
  }
  if (damping_changed) {
    uint32_t semis_q8 = 12u * 256u +
        ((60u * 256u * static_cast<uint32_t>(MulQ15(damping_, damping_))) >> 15) +
        ((24u * 256u * brightness_) >> 15);
    if (semis_q8 > 84u * 256u) semis_q8 = 84u * 256u;
    const uint32_t index = semis_q8 / 1536u;
    const uint32_t fraction = semis_q8 % 1536u;
    damping_scale_ = static_cast<uint16_t>(kDampingScale[index] +
        ((kDampingScale[index + 1] - kDampingScale[index]) * fraction / 1536u));
    for (uint8_t i = 0; i < kVoices; ++i) {
      if (voice_[i].period_q8) {
        const uint32_t period = voice_[i].period_q8 >> 8;
        uint32_t alpha = (2u * damping_scale_ * 32768u) /
            (2u * period + damping_scale_);
        if (alpha > 32767u) alpha = 32767u;
        voice_[i].damping_alpha = static_cast<uint16_t>(alpha);
      }
    }
  }
  if (old_timbre != timbre || old_color != morph) {
    ConfigureResonators(current_period_q8_);
  }
}
void StringQ15::ConfigureVoice(Voice* voice, uint32_t period_q8) {
  Voice& v = *voice;
  if (period_q8 < 4u * 256u) period_q8 = 4u * 256u;
  if (period_q8 > 1020u * 256u) period_q8 = 1020u * 256u;
  v.period_q8 = period_q8;
  uint32_t loss = ((period_q8 >> 8) * feedback_loss_per_sample_) >> 9;
  if (loss > 32767u) loss = 32767u;
  v.feedback_gain = static_cast<uint16_t>(32767u - loss);
  const uint32_t period = period_q8 >> 8;
  uint32_t alpha = (2u * damping_scale_ * 32768u) /
      (2u * period + damping_scale_);
  if (alpha > 32767u) alpha = 32767u;
  v.damping_alpha = static_cast<uint16_t>(alpha);
  // Q15 port of Plaits' dispersion geometry: stretch = n(2-n)*0.225,
  // main delay subtracts stretch*(0.408 - 0.308*stretch)*correction.
  const int32_t n = structure_ > 8519u
      ? MulQ15(structure_ - 8519u, 44281) : 0;
  const int32_t stretch_point = MulQ15(MulQ15(n, 65536 - n), 7373);
  uint32_t ap = static_cast<uint32_t>(MulQ15(period_q8, stretch_point));
  if (ap > 126u * 256u) ap = 126u * 256u;
  v.stretch_delay_q8 = static_cast<uint16_t>(ap);
  const int32_t factor = 13369 - MulQ15(stretch_point, 10093);
  // Keep Plaits' dimensionless dispersion correction at the same pitch:
  // period_q8 is halved at 24 kHz, so double the slope, not the bounds.
  int32_t correction = static_cast<int32_t>((period_q8 * 5u) / 6u);
  if (correction < 32768) correction = 32768;
  if (correction > 68813) correction = 68813;
  const int32_t reduction = MulQ15(MulQ15(ap, factor), correction);
  v.main_delay_q8 = period_q8 > static_cast<uint32_t>(reduction)
      ? period_q8 - reduction : 4u * 256u;
  v.allpass_gain = n ? static_cast<int16_t>(-(n * 20250) / (4915 + n)) : 0;
}
void StringQ15::Trigger(uint32_t period_q8_48k) {
  active_ = static_cast<uint8_t>((active_ + 1) % kVoices);
  ConfigureVoice(&voice_[active_], (period_q8_48k + 1u) >> 1);
  voice_[active_].noise_left = static_cast<uint16_t>(period_q8_48k >> 8);
  // Plaits applies accent to brightness at strike; this port uses fixed 0.8.
  const uint32_t b = brightness_ + ((32767u - brightness_) * 6554u >> 15);
  const uint32_t idx = b >> 11;
  const uint32_t frac = b & 2047u;
  const uint32_t ratio = kExcitationRatioQ8[idx] +
      ((static_cast<int32_t>(kExcitationRatioQ8[idx + 1]) -
        kExcitationRatioQ8[idx]) * frac >> 11);
  const uint32_t period = period_q8_48k >> 8;
  uint32_t fq15 = ratio * 128u / period;
  if (fq15 > 16350u) fq15 = 16350u;
  // Stable one-pole approximation; coefficient is latched per voice.
  const uint32_t x = (fq15 * 205887u) >> 15;
  voice_[active_].excitation_alpha = static_cast<uint16_t>(
      (x * 32768u) / (32768u + x));
  current_period_q8_ = period_q8_48k;
  const uint32_t body_period = period_q8_48k >> 8;
  const uint32_t extra = body_period > 92u
      ? ((body_period - 92u) * 4000u) / (body_period + 400u) : 0u;
  body_gain_q12_ = static_cast<uint16_t>(4096u + (extra > 2400u ? 2400u : extra));
  resonator_timbre_latched_ = resonator_timbre_;
  resonator_upper_weight_ = 9830u +
      ((9830u * resonator_timbre_latched_) >> 15);
  ConfigureResonators(period_q8_48k);
}
void StringQ15::SetPitch(uint32_t period_q8_48k) {
  // Sub-cent changes from ADC noise need not retune three delays and both
  // resonators at the 4 kHz block rate. Larger CV movements still act here.
  const uint32_t delta = period_q8_48k > current_period_q8_
      ? period_q8_48k - current_period_q8_
      : current_period_q8_ - period_q8_48k;
  const uint32_t deadband = current_period_q8_ >> 11;  // about 0.85 cent
  if (!current_period_q8_ || delta > (deadband ? deadband : 1u)) {
    ConfigureVoice(&voice_[active_], (period_q8_48k + 1u) >> 1);
    current_period_q8_ = period_q8_48k;
    const uint32_t body_period = period_q8_48k >> 8;
    const uint32_t extra = body_period > 92u
        ? ((body_period - 92u) * 4000u) / (body_period + 400u) : 0u;
    body_gain_q12_ = static_cast<uint16_t>(4096u + (extra > 2400u ? 2400u : extra));
    ConfigureResonators(period_q8_48k);
  }
}
inline int16_t StringQ15::ReadMain(const int16_t* line, uint16_t write,
                            uint32_t delay_q8) {
  const uint16_t p = static_cast<uint16_t>(
      (write + (delay_q8 >> 8)) & (kMain - 1));
  const int32_t a = line[p];
  const int32_t b = line[(p + 1) & (kMain - 1)];
  return Clip(a + (((b - a) * static_cast<int32_t>(delay_q8 & 255u)) >> 8));
}
inline int16_t StringQ15::ReadStretch(const int16_t* line, uint16_t write,
                               uint16_t delay_q8) {
  uint16_t p = static_cast<uint16_t>((write + (delay_q8 >> 8)) & (kStretch - 1));
  int32_t a = line[p];
  int32_t b = line[(p + 1) & (kStretch - 1)];
  return Clip(a + ((b - a) * (delay_q8 & 255) >> 8));
}
int16_t StringQ15::StepExcitations() {
  int32_t sum = 0;
  for (uint8_t i = 0; i < kVoices; ++i) {
    Voice& v = voice_[i];
    int32_t excitation = 0;
    if (v.noise_left) {
      rng_ ^= rng_ << 13;
      rng_ ^= rng_ >> 17;
      rng_ ^= rng_ << 5;
      const int32_t noise = static_cast<int16_t>(rng_ >> 16);
      v.excitation_lp += MulQ15Voice(noise - v.excitation_lp,
                                     v.excitation_alpha);
      excitation = v.excitation_lp;
      --v.noise_left;
    }
    v.excitation_now = Clip(excitation);
    sum += excitation;
  }
  return Clip(sum >> 2);
}
void StringQ15::StepStrings() {
  int32_t mix = 0;
  for (uint8_t i = 0; i < kVoices; ++i) {
    Voice& v = voice_[i];
    if (!v.period_q8) continue;
    int16_t* main = delay_ + i * (kMain + kStretch);
    int16_t* stretch = main + kMain;
    int32_t delay_q8 = v.main_delay_q8;
    if (structure_ < 7864u) {
      int32_t bend = MulQ15Voice(v.curved, 7864u - structure_);
      delay_q8 -= bend >> 8;
      if (delay_q8 < 4 * 256) delay_q8 = 4 * 256;
      if (delay_q8 > 1020 * 256) delay_q8 = 1020 * 256;
    }
    int32_t signal = ReadMain(main, v.main_write,
                              static_cast<uint32_t>(delay_q8));
    if (v.stretch_delay_q8 >= 4u * 256u) {
      int32_t ap = ReadStretch(stretch, v.stretch_write,
                               v.stretch_delay_q8);
      int32_t write = signal + MulQ15Voice(v.allpass_gain, ap);
      stretch[v.stretch_write] = Clip(write);
      v.stretch_write = static_cast<uint16_t>((v.stretch_write - 1) & 255);
      signal = ap - MulQ15Voice(v.allpass_gain, write);
    }
    if (structure_ < 7864u) {
      int32_t mag = signal < 0 ? -signal : signal;
      v.curved = signal >= 0 ? mag : -mag - (mag >> 1);
    }
    const int32_t excitation = v.excitation_now;
    int32_t input = signal + excitation;
    if (input > 32767) input = 32767;
    if (input < -32768) input = -32768;
    v.damping_lp += MulQ15Voice(input - v.damping_lp, v.damping_alpha);
    int32_t damped = MulQ15Voice(v.damping_lp, v.feedback_gain);
    // Truncate decay toward zero on both signs. Arithmetic right shift
    // alone biases negative Q15 feedback by one LSB per internal sample.
    int32_t dc_feedback;
    if (v.dc_y >= -65536 && v.dc_y <= 65536) {
      // The common case fits a signed 32-bit product. Preserve the old
      // truncation toward zero, including its negative-sample symmetry.
      const int32_t product = v.dc_y * 32754;
      dc_feedback = product >= 0 ? (product >> 15) : -((-product) >> 15);
    } else {
      dc_feedback = v.dc_y >= 0
          ? MulQ15(v.dc_y, 32754) : -MulQ15(-v.dc_y, 32754);
    }
    int32_t dc = damped - v.dc_x + dc_feedback;
    v.dc_x = damped;
    v.dc_y = dc;
    main[v.main_write] = Clip(dc);
    v.main_write = static_cast<uint16_t>((v.main_write - 1) & 1023);
    mix += dc;
  }
  const int16_t dry = Clip(mix >> 2);
  string_dry_ = dry;
}
void StringQ15::Render96(int16_t* output, size_t size) {
  while (size--) {
    int16_t sample;
    if ((half_ & 1u) == 0) {
      last_internal_ = next_internal_;
      const int16_t excitation = StepExcitations();
      int16_t dry, wet;
      if (half_ == 0) {
        last_string_ = string_dry_;
        StepStrings();
        dry = last_string_;
        last_wet_ = next_wet_;
#ifdef STRING_FORGE_DISABLE_RESONATORS
        next_wet_ = 0;
#else
        next_wet_ = ProcessResonators(Clip(
            (static_cast<int32_t>(last_excitation_) + excitation) / 2));
#endif
        wet = last_wet_;
      } else {
        dry = Clip((static_cast<int32_t>(last_string_) + string_dry_) / 2);
        wet = Clip((static_cast<int32_t>(last_wet_) + next_wet_) / 2);
      }
      last_excitation_ = excitation;
      // Keep the wide-band pluck transient at 48 kHz while the resonant
      // string and modal body are updated at 24 kHz.
      int32_t composite = ((static_cast<int32_t>(dry) + wet) * body_gain_q12_ >> 12) +
                          ((static_cast<int32_t>(excitation) * 3) >> 2);
      // Leave the normal playing range unchanged; retain headroom when
      // rapid retriggers stack all three voices and both resonators.
      if (composite > 10000) composite = 10000 + ((composite - 10000) >> 2);
      if (composite < -10000) composite = -10000 + ((composite + 10000) >> 2);
      int16_t next = Clip(composite);
      // Fold at the 48 kHz excitation/composite rate. Interpolating the
      // folded endpoints gives the 96 kHz output without a second fold.
      if (fold_amount_) {
        const uint16_t index = static_cast<uint16_t>(
            static_cast<int32_t>(Clip(static_cast<int32_t>(next) * 2)) + 32768);
        const int32_t folded = stmlib::Interpolate88(braids::ws_tri_fold, index) >> 2;
        next = Clip(static_cast<int32_t>(next) +
            (((folded - next) * fold_amount_) >> 15));
      }
      next_internal_ = next;
      sample = last_internal_;
    } else {
      sample = Clip((static_cast<int32_t>(last_internal_) + next_internal_) / 2);
    }
    half_ = (half_ + 1u) & 3u;
    *output++ = Clip((static_cast<int32_t>(sample) * low_timbre_gain_q12_) >> 12);
  }
}
}  // namespace braidforge_private
