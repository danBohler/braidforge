// Offline-only PLK2 2.1 comparison renderer; not listed in braids/makefile.
#include "braids/plk2_dsp.h"
#include "tools/braids-arm/prototypes/plk2_20_dsp.h"
#include "tools/braids-arm/prototypes/plk2_21_dsp.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

namespace {

const uint32_t kRate = 96000;
const uint32_t kInternalRate = 48000;
const size_t kBlock = 24;
const uint32_t kSeed = 0x20b70202;

struct Scenario {
  const char* name;
  int note;
  uint16_t timbre;
  uint16_t color;
  bool poly;
  uint16_t sample_length;
};

void Write16(FILE* file, uint16_t value) {
  fputc(value & 255, file);
  fputc(value >> 8, file);
}

void Write32(FILE* file, uint32_t value) {
  Write16(file, static_cast<uint16_t>(value));
  Write16(file, static_cast<uint16_t>(value >> 16));
}

uint32_t Increment(int midi_note) {
  const double hz = 440.0 * pow(2.0, (midi_note - 69) / 12.0);
  return static_cast<uint32_t>(hz * 4294967296.0 / kInternalRate + 0.5);
}

bool SaveWav(const std::string& path, const std::vector<int16_t>& pcm) {
  FILE* file = fopen(path.c_str(), "wb");
  if (!file) return false;
  fwrite("RIFF", 1, 4, file);
  Write32(file, 36 + static_cast<uint32_t>(pcm.size() * 2));
  fwrite("WAVEfmt ", 1, 8, file);
  Write32(file, 16);
  Write16(file, 1);
  Write16(file, 1);
  Write32(file, kRate);
  Write32(file, kRate * 2);
  Write16(file, 2);
  Write16(file, 16);
  fwrite("data", 1, 4, file);
  Write32(file, static_cast<uint32_t>(pcm.size() * 2));
  for (size_t i = 0; i < pcm.size(); ++i) {
    Write16(file, static_cast<uint16_t>(pcm[i]));
  }
  const bool good = !ferror(file);
  fclose(file);
  return good;
}

template<class Dsp>
bool Render(Dsp* dsp, const Scenario& scenario, const std::string& path) {
  // One shared set of four lines per render. The three engines run in series;
  // there are never twelve delay lines or a second per-voice state array.
  braids::Plk2VoiceState voices[braids::kPlk2VoiceCount];
  int16_t lines[braids::kPlk2LineStorage];
  memset(lines, 0, sizeof(lines));
  if (!dsp->Init(voices, lines, kSeed)) return false;
  const uint32_t samples = scenario.poly ? kRate * 11 / 5 : kRate * 3 / 2;
  std::vector<int16_t> pcm(samples);
  const int poly_notes[5] = {36, 48, 60, 72, 84};
  const bool steal = strcmp(scenario.name, "poly5_steal") == 0;
  int current_note = scenario.note;
  int16_t block[kBlock];

  for (uint32_t at = 0; at < samples; at += kBlock) {
    if (scenario.poly) {
      for (int event = 0; event < (steal ? 5 : 4); ++event) {
        if (at == static_cast<uint32_t>(event) * kRate / 5) {
          current_note = poly_notes[event];
          dsp->SetPitchIncrement(Increment(current_note));
          dsp->SetControls(scenario.timbre, scenario.color);
          if (!dsp->Trigger()) {
            fprintf(stderr, "%s: trigger failed at %u\n", scenario.name, at);
            return false;
          }
        }
      }
    } else if (at == 0) {
      dsp->SetPitchIncrement(Increment(current_note));
      dsp->SetControls(scenario.timbre, scenario.color);
      if (!dsp->Trigger()) return false;
    }
    dsp->SetPitchIncrement(Increment(current_note));
    dsp->SetControls(scenario.timbre, scenario.color);
    if (!dsp->Render(block, kBlock)) {
      fprintf(stderr, "%s: DSP failed at %u\n", scenario.name, at);
      return false;
    }
    for (size_t i = 0; i < kBlock; ++i) pcm[at + i] = block[i];
  }
  size_t allocated = 0;
  for (size_t i = 0; i < braids::kPlk2VoiceCount; ++i) {
    if (dsp->voices()[i].size) ++allocated;
  }
  if (allocated != (scenario.poly ? 4u : 1u)) {
    fprintf(stderr, "%s: allocated %zu voices\n", scenario.name, allocated);
    return false;
  }
  if (steal) {
    // FIFO: the fifth trigger must replace voice zero, never a later voice.
    for (int i = 0; i < 4; ++i) {
      // The newest voice follows pitch changes before the next trigger;
      // max_phase_increment retains the pitch latched at its own trigger.
      const int expected_note = i == 0 ? poly_notes[4] : poly_notes[i];
      if (dsp->voices()[i].max_phase_increment !=
          Increment(expected_note) * 2u) {
        fprintf(stderr, "%s: FIFO mismatch voice %d got %u expected %u\n",
                scenario.name, i, dsp->voices()[i].max_phase_increment,
                Increment(expected_note) * 2u);
        return false;
      }
    }
  }
  return SaveWav(path, pcm);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: render_plk2_21 OUTPUT_DIRECTORY\n");
    return 2;
  }
  const Scenario scenarios[] = {
    {"m36_mid", 36, 16384, 16384, false, 128},
    {"m60_mid", 60, 16384, 16384, false, 128},
    {"m84_mid", 84, 16384, 16384, false, 128},
    {"m60_lo", 60, 0, 0, false, 128},
    {"m60_hi", 60, 32767, 32767, false, 128},
    {"poly4_mid", 0, 16384, 16384, true, 128},
    {"poly4_hi", 0, 32767, 32767, true, 128},
    {"m60_mid_len64", 60, 16384, 16384, false, 64},
    {"m60_mid_len256", 60, 16384, 16384, false, 256},
  };
  for (size_t i = 0; i < sizeof(scenarios) / sizeof(scenarios[0]); ++i) {
    const Scenario& scenario = scenarios[i];
    const std::string prefix = std::string(argv[1]) + "/";
    braids::Plk2Dsp original;
    braids_prototype::Plk2Dsp classic(braids_prototype::kClassic);
    braids_prototype::Plk2Dsp metal(braids_prototype::kMetal);
    braids_prototype::Plk21Dsp sample(braids_prototype::kSampleExcitation);
    braids_prototype::Plk21Dsp hybrid(braids_prototype::kHybrid);
    sample.SetSampleLength(scenario.sample_length);
    hybrid.SetSampleLength(scenario.sample_length);
    if (!Render(&original, scenario, prefix + "original_" + scenario.name + ".wav") ||
        !Render(&classic, scenario, prefix + "classic_" + scenario.name + ".wav") ||
        !Render(&metal, scenario, prefix + "metal_" + scenario.name + ".wav") ||
        !Render(&sample, scenario, prefix + "sample_" + scenario.name + ".wav") ||
        !Render(&hybrid, scenario, prefix + "hybrid_" + scenario.name + ".wav")) {
      fprintf(stderr, "render failed: %s\n", scenario.name);
      return 1;
    }
    printf("rendered %s\n", scenario.name);
  }
  return 0;
}
