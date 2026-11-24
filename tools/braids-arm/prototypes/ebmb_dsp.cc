// Offline EBMB variants. Kept outside the firmware build and production DSP.
#include "tools/braids-arm/prototypes/ebmb_dsp.h"

#include "braids/resources.h"

#include <string.h>

namespace braids_prototype {
namespace {

uint32_t ScaleIncrement(uint32_t base, uint32_t ratio_q12) {
  const uint64_t scaled = static_cast<uint64_t>(base) * ratio_q12 >> 12;
  return scaled >= 0x80000000ULL ? 0x7fffffffu
                                 : static_cast<uint32_t>(scaled);
}

// Original PCM8 transient written for this prototype; no commercial sample.
// Recorded as a short, decaying bipolar hit at an effective 32 kHz.
const int8_t kCmiAttackPcm8[64] = {
   117, -103,  91, -82,  74, -68,  62, -57,
    53, -49,  45, -42,  39, -36,  33, -31,
    29, -27,  25, -23,  21, -20,  18, -17,
    16, -15,  14, -13,  12, -11,  10, -10,
     9,  -8,   8,  -7,   7,  -6,   6,  -5,
     5,  -5,   4,  -4,   4,  -3,   3,  -3,
     3,  -2,   2,  -2,   2,  -2,   1,  -1,
     1,  -1,   1,  -1,   1,   0,   0,   0
};

}  // namespace

EbmbDsp::EbmbDsp(EbmbMode mode) : mode_(mode) {
  Init();
}

void EbmbDsp::Init() {
  memset(phase_, 0, sizeof(phase_));
  memset(increment_, 0, sizeof(increment_));
  base_increment_ = 0;
  attack_phase_ = 0;
  attack_increment_ = 0;
  timbre_ = 16384;
  color_ = 16384;
  attack_envelope_ = 0;
  feedback_ = 0;
  held_sample_ = 0;
  pcm_phase_ = 64u << 16;
}

void EbmbDsp::SetPitch(uint32_t phase_increment) {
  base_increment_ = phase_increment;
  // Attack oscillator is deliberately capped below Nyquist in the intended
  // EBM bass range (MIDI 36..60); the body remains at the fundamental pitch.
  attack_increment_ = ScaleIncrement(base_increment_, 8u << 12);
  if (attack_increment_ > 0x70000000u) attack_increment_ = 0x70000000u;
  increment_[0] = base_increment_;
  increment_[1] = ScaleIncrement(base_increment_,
      (6u << 12) + (static_cast<uint32_t>(timbre_) * (10u << 12) >> 15));
  increment_[2] = ScaleIncrement(base_increment_, 2u << 12);
  increment_[3] = ScaleIncrement(base_increment_, 3u << 12);
}

void EbmbDsp::SetControls(uint16_t timbre, uint16_t color) {
  timbre_ = timbre > 32767 ? 32767 : timbre;
  color_ = color > 32767 ? 32767 : color;
  SetPitch(base_increment_);
}

void EbmbDsp::Configure(uint32_t phase_increment,
                        uint16_t timbre, uint16_t color) {
  timbre_ = timbre > 32767 ? 32767 : timbre;
  color_ = color > 32767 ? 32767 : color;
  SetPitch(phase_increment);
}

void EbmbDsp::Trigger() {
  attack_phase_ = 0;
  attack_envelope_ = 32767;
  feedback_ = 0;
  pcm_phase_ = 0;
}

void EbmbDsp::Render(int16_t* output, size_t size) {
  if (!output) return;
  const uint16_t attack_decay = static_cast<uint16_t>(
      31800u + (static_cast<uint32_t>(color_) * 900u >> 15));

  for (size_t i = 0; i < size; ++i) {
    phase_[0] += increment_[0];
    phase_[1] += increment_[1];
    phase_[2] += increment_[2];
    phase_[3] += increment_[3];
    attack_phase_ += attack_increment_;

    int32_t sample = 0;
    if (mode_ == kSolidEbm) {
      const int32_t modulator = Sine(phase_[1]);
      const uint32_t depth = 900u +
          (static_cast<uint32_t>(color_) * 13000u >> 15);
      // Unsigned wrap is the phase accumulator's natural modulo-2^32 domain.
      const uint32_t phase_offset =
          static_cast<uint32_t>(modulator) * depth * 4u;
      const int32_t carrier = Sine(phase_[0] + phase_offset);
      const int32_t second = Sine(phase_[2]);
      const int32_t third = Sine(phase_[3]);
      const int32_t family = static_cast<int32_t>(timbre_);
      const int32_t harmonic = second +
          (third * (family >> 1) >> 15);
      const int32_t body = carrier * (30000 - (family >> 2)) >> 15;
      sample = body + (harmonic * (family >> 2) >> 15);
      const int32_t attack = Sine(attack_phase_) * attack_envelope_ >> 15;
      sample += attack * (1800 + (color_ >> 1)) >> 15;
      sample = Shape(sample);
      sample = sample * 27000 >> 15;
    } else if (mode_ == kCmiBass) {
      const int32_t sine = Sine(phase_[0]);
      const int32_t formant = Table(braids::wav_formant_square, phase_[0]);
      const int32_t comb = Table(braids::wav_bandlimited_comb_0, phase_[0]);
      const uint32_t t = timbre_;
      int32_t wave;
      if (t < 16384) {
        wave = sine + ((formant - sine) * static_cast<int32_t>(t) >> 14);
      } else {
        wave = formant + ((comb - formant) *
            static_cast<int32_t>(t - 16384) >> 14);
      }
      const int32_t sub = Sine(phase_[0]);
      int32_t body = (sub * 18000 + wave * 10000) >> 15;
      const uint8_t bit_loss = static_cast<uint8_t>(color_ >> 13);
      if (bit_loss) {
        const int32_t shift = bit_loss > 4 ? 4 : bit_loss;
        const int32_t quantum = 1 << shift;
        // Arithmetic shift deliberately rounds negative PCM downward, like a
        // simple low-bit DAC; this maps to a register shift, not SDIV.
        body = (body >> shift) * quantum;
      }
      body = Shape(body);
      sample = body * 25000 >> 15;
      if (pcm_phase_ < (64u << 16)) {
        const uint32_t index = pcm_phase_ >> 16;
        const int32_t pcm = static_cast<int32_t>(kCmiAttackPcm8[index]) * 256;
        const uint32_t fraction = pcm_phase_ & 0xffff;
        const int32_t next = index < 63 ?
            static_cast<int32_t>(kCmiAttackPcm8[index + 1]) * 256 : 0;
        const int32_t interpolated = pcm +
            ((next - pcm) * static_cast<int32_t>(fraction >> 8) >> 8);
        sample += (interpolated * attack_envelope_ >> 15) * 5500 >> 15;
        // COLOR sweeps the original attack playback rate from 32 to 96 kHz:
        // the high end is shorter and more brittle, not merely quieter.
        pcm_phase_ += 21845u +
            (static_cast<uint32_t>(color_) * 43691u >> 15);
      }
    } else {
      const int32_t modulator = Sine(phase_[1]);
      const int32_t feedback = feedback_;
      const uint32_t phase_depth = 3500u +
          (static_cast<uint32_t>(color_) * 12000u >> 15);
      const int32_t modulation_sum = modulator *
          static_cast<int32_t>(phase_depth) +
          feedback * static_cast<int32_t>(color_ >> 1);
      const uint32_t phase_offset =
          static_cast<uint32_t>(modulation_sum) * 4u;
      const int32_t distorted = Sine(phase_[0] + phase_offset);
      const int32_t fundamental = Sine(phase_[0]);
      const int32_t metal = Sine(attack_phase_ + (phase_[0] >> 2));
      const int32_t attack = metal * attack_envelope_ >> 15;
      const int32_t blend = 6500 + (color_ >> 2);
      sample = (fundamental * (24000 - blend) + distorted * blend) >> 15;
      sample += attack * (1200 + (color_ >> 2)) >> 15;
      sample = Shape(sample);
      sample = sample * 26000 >> 15;
      feedback_ = static_cast<int16_t>(sample);
    }

    output[i] = Clip(sample);
    attack_envelope_ = static_cast<uint16_t>(
        static_cast<uint32_t>(attack_envelope_) * attack_decay >> 15);
  }
}

int16_t EbmbDsp::Sine(uint32_t phase) {
  const uint8_t index = static_cast<uint8_t>(phase >> 24);
  const uint16_t fraction = static_cast<uint16_t>(phase >> 8);
  const int32_t a = braids::wav_sine[index];
  const int32_t b = braids::wav_sine[index + 1];
  return static_cast<int16_t>(a + ((b - a) * fraction >> 16));
}

int16_t EbmbDsp::Table(const int16_t* table, uint32_t phase) {
  const uint8_t index = static_cast<uint8_t>(phase >> 24);
  const uint8_t fraction = static_cast<uint8_t>(phase >> 16);
  const int32_t a = table[index];
  const int32_t b = table[index == 255 ? 0 : index + 1];
  return static_cast<int16_t>(a + ((b - a) * fraction >> 8));
}

int16_t EbmbDsp::Clip(int32_t value) {
  if (value > 32767) value = 32767;
  if (value < -32768) value = -32768;
  return static_cast<int16_t>(value);
}

int16_t EbmbDsp::Shape(int32_t value) const {
  const int32_t drive = 1500 + (static_cast<uint32_t>(color_) * 12500u >> 15);
  // The waveshaper operates on PCM16. An over-range sum would overflow the
  // signed multiply before the final clip, so bound it at the input instead.
  const int32_t input = Clip(value);
  const int32_t magnitude = input < 0 ? -input : input;
  const int32_t square_q15 = input * magnitude >> 15;
  const int32_t shaped = input + (square_q15 * drive >> 15);
  return Clip(shaped);
}

}  // namespace braids_prototype
