// Host-only renderer for three EBMB variants and the unchanged FMBS baseline.
#include "braids/new_oscillators.h"
#include "tools/braids-arm/prototypes/ebmb_dsp.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>

namespace {

const uint32_t kRate = 96000;
const uint32_t kBlock = 24;

struct Scenario {
  const char* name;
  int note;
  uint16_t timbre;
  uint16_t color;
  bool sequence;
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
  // Equal temperament, with A4=440 Hz; this runs only in the host renderer.
  const double frequency = 440.0 *
      __builtin_pow(2.0, static_cast<double>(midi_note - 69) / 12.0);
  return static_cast<uint32_t>(frequency * 4294967296.0 / kRate + 0.5);
}

bool OpenWav(const std::string& path, uint32_t samples, FILE** result) {
  FILE* file = fopen(path.c_str(), "wb");
  if (!file) return false;
  fwrite("RIFF", 1, 4, file);
  Write32(file, 36 + samples * 2);
  fwrite("WAVEfmt ", 1, 8, file);
  Write32(file, 16);
  Write16(file, 1);
  Write16(file, 1);
  Write32(file, kRate);
  Write32(file, kRate * 2);
  Write16(file, 2);
  Write16(file, 16);
  fwrite("data", 1, 4, file);
  Write32(file, samples * 2);
  *result = file;
  return !ferror(file);
}

template<typename Dsp>
bool Render(Dsp* dsp, const Scenario& scenario, const std::string& path) {
  const uint32_t samples = scenario.sequence ? kRate * 2 : kRate * 6 / 5;
  FILE* file = 0;
  if (!OpenWav(path, samples, &file)) return false;
  dsp->Init();
  int16_t block[kBlock];
  const int notes[8] = {36, 43, 48, 55, 43, 36, 60, 48};
  uint32_t next_event = 0;
  uint32_t last_peak = 0;
  uint64_t square_sum = 0;
  uint32_t clips = 0;
  for (uint32_t at = 0; at < samples; at += kBlock) {
    if (!scenario.sequence && at == 0) {
      dsp->SetPitch(Increment(scenario.note));
      dsp->SetControls(scenario.timbre, scenario.color);
      dsp->Trigger();
    }
    if (scenario.sequence && next_event < 8) {
      const uint32_t event_sample = static_cast<uint32_t>(
          static_cast<uint64_t>(next_event) * kRate * 60 / (136 * 4));
      if (at >= event_sample) {
        dsp->SetPitch(Increment(notes[next_event]));
        dsp->SetControls(scenario.timbre, scenario.color);
        dsp->Trigger();
        ++next_event;
      }
    }
    dsp->Render(block, kBlock);
    for (uint32_t i = 0; i < kBlock; ++i) {
      const int32_t magnitude = block[i] < 0 ?
          -static_cast<int32_t>(block[i]) : block[i];
      if (static_cast<uint32_t>(magnitude) > last_peak)
        last_peak = static_cast<uint32_t>(magnitude);
      if (magnitude >= 32767) ++clips;
      square_sum += static_cast<uint32_t>(block[i] * block[i]);
      Write16(file, static_cast<uint16_t>(block[i]));
    }
  }
  const bool good = !ferror(file);
  fclose(file);
  const double rms = __builtin_sqrt(static_cast<double>(square_sum) / samples);
  printf("%-10s %-15s peak=%5u rms=%8.2f clipped=%u triggers=%u\n",
      path.substr(path.find_last_of('/') + 1).c_str(), scenario.name,
      last_peak, rms, clips, scenario.sequence ? next_event : 1);
  return good && (!scenario.sequence || next_event == 8) &&
      last_peak < 32767 && clips == 0;
}

template<typename Dsp>
bool RenderScenario(const Scenario& scenario, const std::string& directory,
                    const char* engine, Dsp* dsp) {
  return Render(dsp, scenario, directory + "/" + engine + "_" + scenario.name + ".wav");
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: render_ebmb OUTPUT_DIRECTORY\n");
    return 2;
  }
  const uint16_t controls[3] = {0, 16384, 32767};
  const char* control_names[3] = {"lo", "mid", "hi"};
  Scenario scenarios[16];
  char generated_names[9][24];
  size_t count = 0;
  for (int note : {36, 48, 60}) {
    for (int position = 0; position < 3; ++position) {
      char* name = generated_names[count];
      snprintf(name, 24, "m%d_%s", note, control_names[position]);
      scenarios[count++] = Scenario{name, note, controls[position],
                                    controls[position], false};
    }
  }
  // At MIDI 48, isolate each macro's three points around the center setting.
  const char* axis_names[6] = {
      "m48_tlo", "m48_tmid", "m48_thi", "m48_clo", "m48_cmid", "m48_chi"};
  for (int i = 0; i < 6; ++i) {
    const bool timbre_axis = i < 3;
    const int position = i % 3;
    scenarios[count++] = Scenario{axis_names[i], 48,
        timbre_axis ? controls[position] : controls[1],
        timbre_axis ? controls[1] : controls[position], false};
  }
  scenarios[count++] = Scenario{"ebm_136bpm", 48, 16384, 16384, true};

  braids::FmbsDsp original;
  braids_prototype::EbmbDsp solid(braids_prototype::kSolidEbm);
  braids_prototype::EbmbDsp cmi(braids_prototype::kCmiBass);
  braids_prototype::EbmbDsp industrial(braids_prototype::kIndustrialBass);
  for (size_t i = 0; i < count; ++i) {
    const Scenario& s = scenarios[i];
    if (!RenderScenario(s, argv[1], "fmbs", &original) ||
        !RenderScenario(s, argv[1], "solid", &solid) ||
        !RenderScenario(s, argv[1], "cmi", &cmi) ||
        !RenderScenario(s, argv[1], "industrial", &industrial)) {
      fprintf(stderr, "scenario failed: %s\n", s.name);
      return 1;
    }
  }
  return 0;
}
