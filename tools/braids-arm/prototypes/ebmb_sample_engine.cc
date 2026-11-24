// Fixed-point EBSM engine, included by braids/experimental_07b8.cc.
#include "tools/braids-arm/prototypes/ebmb_sample_engine.h"
#include "tools/braids-arm/prototypes/ebmb_sample_data.h"

namespace braids_sample_prototype {
namespace {
const uint32_t kRootAttackMultiplierQ32 = 24047562u;
const uint32_t kTableStartPhase = 123u << 23;
const uint16_t kTableGainQ15 = 22285;  // PCM8 scale and static splice gain.
const uint16_t kAttackGainQ15 = 33621; // Original PCM8 attack decode scale.
}

EbmbSampleEngine::EbmbSampleEngine() { Init(); }

void EbmbSampleEngine::Init() {
  pitch_increment_ = 0;
  body_phase_ = kTableStartPhase;
  attack_phase_q16_ = 1152u << 16;
  attack_step_q16_ = 0;
  lowpass_state_ = 0;
  timbre_ = 16384;
  color_ = 16384;
  fade_start_ = 864;
  fade_end_ = 1152;
  fade_step_q15_ = 114;
  crush_bits_ = 0;
  hybrid_ = true;
}

void EbmbSampleEngine::SetPitchIncrement(uint32_t increment) {
  if (increment == pitch_increment_) return;
  pitch_increment_ = increment;
  // One multiply per pitch change, never per sample. At C2, attack source
  // advances one 24 kHz PCM sample per four 96 kHz output samples.
  attack_step_q16_ = static_cast<uint32_t>(
      (static_cast<uint64_t>(increment) * kRootAttackMultiplierQ32) >> 32);
}

void EbmbSampleEngine::SetControls(uint16_t timbre, uint16_t color) {
  timbre_ = timbre > 32767 ? 32767 : timbre;
  color_ = color > 32767 ? 32767 : color;
  // COLOR 0..mid changes attack length from 24 to 48 ms; above mid it
  // increases drive. The middle reproduces the reference splice timing.
  fade_end_ = static_cast<uint16_t>(
      576u + (static_cast<uint32_t>(color_ < 16384 ? color_ : 16384) *
               576u >> 14));
  fade_start_ = static_cast<uint16_t>(fade_end_ * 3u / 4u);
  fade_step_q15_ = static_cast<uint16_t>(
      32767u / (fade_end_ - fade_start_));
  crush_bits_ = static_cast<uint8_t>(
      (static_cast<uint32_t>(color_ > 16384 ? color_ - 16384 : 0) * 9u)
      >> 14);
}

void EbmbSampleEngine::Trigger() {
  body_phase_ = kTableStartPhase;
  attack_phase_q16_ = 0;
  lowpass_state_ = 0;
}

int16_t EbmbSampleEngine::Clip(int32_t value) {
  if (value > 32767) return 32767;
  if (value < -32768) return -32768;
  return static_cast<int16_t>(value);
}

int32_t EbmbSampleEngine::TableSample() const {
  const uint16_t index = static_cast<uint16_t>(body_phase_ >> 23);
  const uint16_t next = static_cast<uint16_t>((index + 1) & 511);
  const uint16_t fraction = static_cast<uint16_t>(body_phase_ >> 8) & 32767;
  const int32_t a = kSynth2Wave[index];
  const int32_t b = kSynth2Wave[next];
  const int32_t pcm16 = a * 256 + ((b - a) * fraction >> 7);
  return pcm16 * kTableGainQ15 >> 15;
}

int32_t EbmbSampleEngine::AttackSample() const {
  const uint16_t index = static_cast<uint16_t>(attack_phase_q16_ >> 16);
  if (index >= 1152) return 0;
  const uint8_t fraction = static_cast<uint8_t>(attack_phase_q16_ >> 8);
  const int32_t a = kSynth2Attack24[index];
  const int32_t b = index < 1151 ? kSynth2Attack24[index + 1] : 0;
  const int32_t pcm16 = a * 256 + (b - a) * fraction;
  return pcm16 * kAttackGainQ15 >> 15;
}

void EbmbSampleEngine::Render(int16_t* output, size_t size) {
  if (!output) return;
  for (size_t i = 0; i < size; ++i) {
    int32_t body = TableSample();
    lowpass_state_ += (body - lowpass_state_) >> 3;
    // TIMBRE: dark low-pass -> original sampled body -> bright emphasis.
    if (timbre_ < 16384) {
      body = (lowpass_state_ * (16384 - timbre_) + body * timbre_) >> 14;
    } else if (timbre_ > 16384) {
      body += ((body - lowpass_state_) * (timbre_ - 16384)) >> 14;
      body = body * (32767 - ((timbre_ - 16384) >> 2)) >> 15;
    }
    int32_t sample = body;
    if (hybrid_ && (attack_phase_q16_ >> 16) < fade_end_) {
      const uint16_t index = static_cast<uint16_t>(attack_phase_q16_ >> 16);
      const int32_t attack = AttackSample();
      if (index <= fade_start_) {
        sample = attack;
      } else {
        int32_t blend = static_cast<int32_t>(index - fade_start_) *
                        fade_step_q15_;
        if (blend > 32767) blend = 32767;
        sample = (attack * (32767 - blend) + body * blend) >> 15;
      }
    }
    if (color_ > 16384) {
      const int32_t input = Clip(sample);
      const int32_t magnitude = input < 0 ? -input : input;
      const int32_t drive = (color_ - 16384) >> 1;
      // A bounded soft curve: y = x + drive*x*(1-|x|). It adds harmonics
      // without pushing full-scale source peaks into hard clipping.
      const int32_t curve = (input * (32767 - magnitude)) >> 15;
      sample = input + ((curve * drive) >> 15);
      // Progressive PCM-style quantization gives COLOR a distinct digital
      // texture while retaining the fundamental and avoiding gain jumps.
      const uint32_t magnitude_q = static_cast<uint32_t>(sample < 0 ? -sample : sample);
      const int32_t quantized = static_cast<int32_t>(
          (magnitude_q >> crush_bits_) << crush_bits_);
      sample = sample < 0 ? -quantized : quantized;
    }
    output[i] = Clip(sample);
    body_phase_ += pitch_increment_ >> 1;
    if (attack_phase_q16_ < (1152u << 16)) {
      attack_phase_q16_ += attack_step_q16_;
    }
  }
}

}  // namespace braids_sample_prototype
