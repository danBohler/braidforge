// Offline PLK2 2.1 sample experiments, copied from PLK2 2.0.
// Deliberately absent from the firmware makefile.
#include "tools/braids-arm/prototypes/plk2_21_dsp.h"
#include "tools/braids-arm/prototypes/plk2_21_sample.h"

#include <string.h>

namespace braids_prototype {
namespace {

using braids::kPlk2VoiceCount;
using braids::kPlk2LineStride;

typedef char Plk21VoiceStateSizeCheck[sizeof(Plk2VoiceState) == 48 ? 1 : -1];

const uint32_t kPhaseShift = 22;
const uint32_t kMaximumIncrement = 2u << kPhaseShift;
const uint8_t kMaximumDelayCatchup = 6;
const uint8_t kStealFadeInternalSamples = 32;
const uint16_t kDecayGainTable[65] = {
    32767, 28917, 25519, 22520, 19874, 17539, 15478, 13659, 12054, 10638,
    9388, 8285, 7311, 6452, 5694, 5025, 4435, 3913, 3454, 3048, 2690,
    2374, 2095, 1849, 1631, 1440, 1271, 1121, 989, 873, 771, 680, 600,
    530, 467, 412, 364, 321, 283, 250, 221, 195, 172, 152, 134, 118,
    104, 92, 81, 72, 63, 56, 49, 43, 38, 34, 30, 26, 23, 21, 18, 16,
    14, 12, 11};

}  // namespace

Plk21Dsp::Plk21Dsp(Plk21Mode mode)
    : voices_(0),
      delay_lines_(0),
      rng_state_(1),
      phase_increment_(0),
      damp_(16384),
      decay_(16384),
      mix_gain_(mode == kSampleExcitation ? 18000 : 18500),
      nominal_mix_gain_(mode == kSampleExcitation ? 18000 : 18500),
      blocks_since_trigger_(255),
      active_voice_(3),
      previous_output_sample_(0),
      initialized_(false),
      mode_(mode),
      sample_length_(128) {
}

bool Plk21Dsp::Init(Plk2VoiceState* voices,
                   int16_t* delay_lines,
                   uint32_t seed) {
  if (!voices || !delay_lines) return false;
  voices_ = voices;
  delay_lines_ = delay_lines;
  memset(voices_, 0, sizeof(Plk2VoiceState) * kPlk2VoiceCount);
  // The delay storage is shared with PLUK and other digital algorithms.
  // Each newly triggered voice fills its line before the feedback phase, so
  // clearing all 8 KiB at a SHAPE change would only delay an audio block.
  rng_state_ = seed ? seed : 1;
  memset(previous_line_size_, 0, sizeof(previous_line_size_));
  memset(previous_line_start_, 0, sizeof(previous_line_start_));
  memset(transient_age_, 0, sizeof(transient_age_));
  phase_increment_ = 0;
  damp_ = 16384;
  decay_ = 16384;
  // Compare a stronger single-string level; dense triggers still invoke the
  // original temporary -10 dB headroom path. These are offline candidates.
  mix_gain_ = mode_ == kSampleExcitation ? 18000 : 18500;
  nominal_mix_gain_ = mix_gain_;
  blocks_since_trigger_ = 255;
  active_voice_ = 3;
  previous_output_sample_ = 0;
  initialized_ = true;
  return true;
}

void Plk21Dsp::SetPitchIncrement(uint32_t phase_increment) {
  phase_increment_ = phase_increment;
  if (!initialized_) return;
  Plk2VoiceState* voice = &voices_[active_voice_];
  if (voice->size) {
    voice->phase_increment = phase_increment < voice->max_phase_increment
        ? phase_increment : voice->max_phase_increment;
  }
}

void Plk21Dsp::SetControls(uint16_t damp, uint16_t decay) {
  damp_ = damp > 32767 ? 32767 : damp;
  decay_ = decay > 32767 ? 32767 : decay;
  // Existing voices are intentionally untouched. These values are latched by
  // Trigger() into the next voice, matching the 2hp control behavior.
}

void Plk21Dsp::SetMixGain(uint16_t gain_q15) {
  nominal_mix_gain_ = gain_q15 > 32767 ? 32767 : gain_q15;
  mix_gain_ = nominal_mix_gain_;
}

void Plk21Dsp::SetSampleLength(uint16_t samples) {
  if (samples == 64 || samples == 128 || samples == 256) {
    sample_length_ = samples;
  }
}

bool Plk21Dsp::Trigger() {
  if (!initialized_ || !phase_increment_) return false;

  // A new attack masks the small level step. Repeated triggers closer than
  // 4 ms get extra headroom; isolated notes keep the stronger mix.
  if (blocks_since_trigger_ < 16 && mix_gain_ > 10362) mix_gain_ = 10362;
  blocks_since_trigger_ = 0;

  active_voice_ = static_cast<uint8_t>(
      (active_voice_ + 1) % kPlk2VoiceCount);
  transient_age_[active_voice_] = 0;
  Plk2VoiceState* voice = &voices_[active_voice_];
  previous_line_size_[active_voice_] = static_cast<uint16_t>(voice->size);
  previous_line_start_[active_voice_] =
      static_cast<uint16_t>(voice->initialization_ptr);
  if (voice->size) {
    voice->steal_tail_sample = voice->previous_sample;
    voice->steal_fade_remaining = kStealFadeInternalSamples;
  } else {
    voice->steal_tail_sample = 0;
    voice->steal_fade_remaining = 0;
  }
  voice->previous_sample = 0;
  uint32_t increment = phase_increment_;
  voice->shift = 0;
  while (increment > kMaximumIncrement && voice->shift < 10) {
    increment >>= 1;
    ++voice->shift;
  }

  voice->size = 1024u >> voice->shift;
  voice->mask = voice->size - 1;
  voice->write_ptr = 0;
  voice->excitation_previous = 0;
  voice->phase = 0;
  voice->phase_increment = phase_increment_;
  voice->max_phase_increment = phase_increment_ > 0x7fffffffu
      ? 0xffffffffu : phase_increment_ << 1;
  voice->initialization_ptr = voice->size;
  // The original PLK2 never reads this byte after triggering. Reuse it to
  // latch COLOR's spectral evolution for the metal-only output tap.
  voice->polyphony_assigner = static_cast<uint8_t>(decay_ >> 7);
  voice->damp = damp_;
  voice->decay_gain = DecayGain(decay_, phase_increment_);
  return true;
}

bool Plk21Dsp::Render(int16_t* output, size_t output_samples) {
  if (!initialized_ || !output || (output_samples & 1)) return false;

  if (blocks_since_trigger_ < 255) ++blocks_since_trigger_;
  if (blocks_since_trigger_ > 16 && mix_gain_ < nominal_mix_gain_) {
    const uint16_t difference = nominal_mix_gain_ - mix_gain_;
    mix_gain_ += (difference + 7) >> 3;
  }

  size_t remaining = output_samples;
  while (remaining) {
    int32_t sample = 0;
    for (size_t i = 0; i < kPlk2VoiceCount; ++i) {
      Plk2VoiceState* voice = &voices_[i];
      if (!voice->size) continue;
      int16_t* line = delay_lines_ + i * kPlk2LineStride;
      int32_t voice_sample;

      if (voice->initialization_ptr) {
        const uint32_t index = --voice->initialization_ptr;
        // Blend the previous PLK2 string on a stolen voice. Never use bytes
        // left by PLUK or another algorithm when the line was not initialized
        // by this PLK2 instance.
        const int32_t old_sample = index >= previous_line_start_[i] &&
            index < previous_line_size_[i]
            ? line[index] : 0;
        const int32_t noise = RandomSample();
        // Keep the noisy pick attack, with a little correlation between
        // adjacent delay cells to add low-mid body to the string.
        const int32_t previous = voice->excitation_previous;
        const uint32_t age = voice->size - 1 - index;
        const uint32_t accent = age < 32 ? 32 - age : 0;
        int32_t shaped;
        if (mode_ == kSampleExcitation) {
          // Dark-to-bright pick: TIMBRE affects both the initial noise color
          // and the loop filter. Accent only the first 32 internal samples.
          const int32_t dark = Clip((noise + 3 * previous) * 5 >> 4);
          const int32_t bright = Clip(noise - (previous >> 2));
          shaped = dark +
              ((bright - dark) * static_cast<int32_t>(voice->damp) >> 15);
          shaped += ((noise - previous) * static_cast<int32_t>(accent)) >> 7;
        } else {
          // A harder pick and a bright, differentiated noise component.
          const int32_t defined = (noise + previous) >> 1;
          const int32_t metal = Clip(noise - ((3 * previous) >> 2));
          shaped = defined +
              ((metal - defined) * static_cast<int32_t>(voice->damp) >> 15);
          shaped += ((noise - previous) * static_cast<int32_t>(accent)) >> 6;
        }
        if (mode_ == kSampleExcitation && age < sample_length_) {
          // Blend real pluck detail into the new delay line. At high TIMBRE
          // the recorded attack dominates; remaining cells retain the
          // established stochastic KS excitation. No per-voice PCM buffer.
          const int32_t recorded =
              ((static_cast<int32_t>(kHarpTransient[age]) *
                    (32767 - voice->damp) +
                static_cast<int32_t>(kZitherTransient[age]) *
                    voice->damp) >> 15) * 128;
          const int32_t amount = 4096 + (voice->damp >> 2);
          shaped += ((recorded - shaped) * amount) >> 15;
        }
        const int32_t excitation = (old_sample + 3 * Clip(shaped)) >> 2;
        voice->excitation_previous = noise;
        line[index] = Clip(excitation);
        if (index == 0) line[voice->size] = line[0];
        if (index == 0 && mode_ == kHybrid) voice->excitation_previous = 0;
        voice_sample = line[index];
      } else {
        voice->phase += voice->phase_increment;
        const uint32_t phase_index =
            voice->phase >> (kPhaseShift + voice->shift);
        uint32_t read_ptr = (phase_index + 2) & voice->mask;
        uint32_t write_ptr = voice->write_ptr;
        const uint32_t catchup_count = (read_ptr - write_ptr) & voice->mask;
        // A voice starts with write_ptr at zero while the read position has a
        // fixed +2 offset. Its first catch-up therefore needs at most 6 cells.
        // Afterwards, Trigger() chooses shift so phase_increment <= 2 * the
        // normalization limit; SetPitchIncrement() caps bends at 2x that
        // value, making each phase step less than 5 delay cells. Keep a hard
        // bound for corrupted state rather than walking an entire delay line.
        if (catchup_count > kMaximumDelayCatchup) return false;
        for (uint32_t cells = catchup_count; cells; --cells) {
          const uint32_t next = (write_ptr + 1) & voice->mask;
          const int32_t a = line[write_ptr];
          const int32_t b = line[next];
          // DAMP is a stable blend between the unfiltered sample and a
          // two-point averaging filter. The latter removes high harmonics.
          const int32_t average = (a + b) >> 1;
          const uint16_t filter = mode_ == kSampleExcitation
              ? static_cast<uint16_t>(32767 - voice->damp)
              : static_cast<uint16_t>((32767 - voice->damp) >> 2);
          int32_t filtered = a + ((average - a) * filter >> 15);
          const int32_t feedback =
              filtered * voice->decay_gain >> 15;
          line[write_ptr] = Clip(feedback);
          if (write_ptr == 0) line[voice->size] = line[0];
          write_ptr = next;
        }
        voice->write_ptr = write_ptr;
        voice_sample = Interpolate(line, voice->phase, voice->shift);
        if (mode_ == kHybrid) {
          // Shape the output spectrum without draining the string's feedback
          // loop. COLOR also sets how long this comb-colored attack evolves.
          const uint32_t fade_shift = 10 +
              (voice->polyphony_assigner >> 6);
          const uint32_t fade_samples = 1u << fade_shift;
          const uint32_t age = static_cast<uint32_t>(
              voice->excitation_previous);
          if (age < fade_samples) {
            const int32_t tap = line[(phase_index + 3) & voice->mask];
            const uint32_t comb_base =
                (voice->damp >> 3) + (voice->polyphony_assigner << 4);
            const uint32_t comb =
                comb_base * (fade_samples - age) >> fade_shift;
            voice_sample += (tap - voice_sample) *
                static_cast<int32_t>(comb) >> 15;
          }
          if (age < 8192) ++voice->excitation_previous;
        }
      }
      if (voice->steal_fade_remaining) {
        const uint8_t progress = static_cast<uint8_t>(
            kStealFadeInternalSamples - voice->steal_fade_remaining);
        const uint8_t new_position = progress + 1;
        const uint8_t tail_position =
            kStealFadeInternalSamples - new_position;
        voice_sample = (static_cast<int32_t>(voice->steal_tail_sample) *
                            tail_position +
                        voice_sample * new_position) >> 5;
        --voice->steal_fade_remaining;
      }
      if (mode_ == kHybrid && transient_age_[i] < sample_length_) {
        // The transient is an output-only layer: the string feedback remains
        // the unmodified Metal 2.0 network. Its final 16 cells taper to zero.
        const uint16_t age = transient_age_[i]++;
        const int32_t tail = age + 16 < sample_length_
            ? 16 : sample_length_ - age;
        const int32_t amount = 4096 + (voice->damp >> 2);
        const int32_t recorded =
            ((static_cast<int32_t>(kHarpTransient[age]) *
                  (32767 - voice->damp) +
              static_cast<int32_t>(kZitherTransient[age]) *
                  voice->damp) >> 15) * 128;
        voice_sample += (((recorded * amount) >> 15) * tail) >> 4;
      }
      voice->previous_sample = Clip(voice_sample);
      sample += voice_sample;
    }

    if (mix_gain_ != 32767) {
      // Halve before multiplication so the worst four-voice sum remains in
      // signed 32-bit range on Cortex-M3; this is testable headroom, not a
      // mandatory fixed attenuation.
      sample = ((sample >> 1) * static_cast<int32_t>(mix_gain_)) >> 14;
    }
    sample = Clip(sample);
    output[0] = static_cast<int16_t>(
        (static_cast<int32_t>(previous_output_sample_) + sample) >> 1);
    output[1] = static_cast<int16_t>(sample);
    previous_output_sample_ = static_cast<int16_t>(sample);
    output += 2;
    remaining -= 2;
  }
  return true;
}

uint32_t Plk21Dsp::RandomWord() {
  uint32_t x = rng_state_;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  rng_state_ = x ? x : 1;
  return rng_state_;
}

int16_t Plk21Dsp::RandomSample() {
  return static_cast<int16_t>(RandomWord() >> 16);
}

uint16_t Plk21Dsp::DecayGain(uint16_t decay,
                            uint32_t phase_increment) const {
  // Square the normalized control to allocate more travel to short notes.
  // The same 40 ms..10 s nominal T60 endpoints remain. This work is done at
  // trigger time, never in the audio sample loop.
  const uint32_t curved =
      (static_cast<uint32_t>(decay) * decay + 16383) >> 15;
  const uint32_t decay_time_ms = 40 +
      static_cast<uint32_t>((static_cast<uint64_t>(curved) * 9960 + 16383) >> 15);
  uint32_t frequency_hz = static_cast<uint32_t>(
      (static_cast<uint64_t>(phase_increment) * 48000) >> 32);
  if (!frequency_hz) frequency_hz = 1;
  const uint32_t denominator = decay_time_ms * frequency_hz;
  const uint32_t x_q12 = (28295168 + denominator / 2) / denominator;
  uint32_t table_index = x_q12 >> 9;
  if (table_index >= 64) return kDecayGainTable[64];
  const uint32_t fraction = x_q12 & 511;
  const int32_t start = kDecayGainTable[table_index];
  const int32_t delta =
      static_cast<int32_t>(kDecayGainTable[table_index + 1]) - start;
  return static_cast<uint16_t>(start + (delta * fraction >> 9));
}

int16_t Plk21Dsp::Clip(int32_t sample) {
  if (sample < -32767) sample = -32767;
  if (sample > 32767) sample = 32767;
  return static_cast<int16_t>(sample);
}

int16_t Plk21Dsp::Interpolate(const int16_t* line,
                             uint32_t phase,
                             uint32_t shift) {
  const uint32_t shifted_phase = phase >> shift;
  const uint32_t index = shifted_phase >> 22;
  const uint32_t fraction = (shifted_phase >> 14) & 0xff;
  const int32_t a = line[index];
  const int32_t b = line[index + 1];
  return static_cast<int16_t>(a + ((b - a) * fraction >> 8));
}

}  // namespace braids_prototype
