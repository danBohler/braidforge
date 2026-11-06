// Offline comparison against the actual 07B7.2 production oscillators.
#include "braids/new_oscillators.h"
#include "tools/braids-arm/prototypes/inhr_fmbs_20_dsp.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>

namespace {
const uint32_t kRate = 96000;
const uint32_t kBlock = 24;
const uint32_t kSamples = kRate * 2;

void Put16(FILE* file, uint16_t value) {
  fputc(value & 255, file);
  fputc(value >> 8, file);
}
void Put32(FILE* file, uint32_t value) {
  Put16(file, static_cast<uint16_t>(value));
  Put16(file, static_cast<uint16_t>(value >> 16));
}
bool OpenWav(const char* path, FILE** file) {
  *file = fopen(path, "wb");
  if (!*file) return false;
  fwrite("RIFF", 1, 4, *file); Put32(*file, 36 + 2 * kSamples);
  fwrite("WAVEfmt ", 1, 8, *file); Put32(*file, 16);
  Put16(*file, 1); Put16(*file, 1); Put32(*file, kRate);
  Put32(*file, 2 * kRate); Put16(*file, 2); Put16(*file, 16);
  fwrite("data", 1, 4, *file); Put32(*file, 2 * kSamples);
  return !ferror(*file);
}
uint32_t Increment(uint8_t midi) {
  const double hz = 440.0 * pow(2.0, (static_cast<int>(midi) - 69) / 12.0);
  return static_cast<uint32_t>(hz * 4294967296.0 / kRate);
}
bool Render(const char* root, bool inhr, uint8_t midi,
            uint16_t timbre, uint16_t color) {
  const char* engine = inhr ? "inhr" : "fmbs";
  const char* type[2] = {"original", "variant"};
  char path[2][512];
  FILE* file[2] = {NULL, NULL};
  for (int i = 0; i < 2; ++i) {
    snprintf(path[i], sizeof(path[i]), "%s/%s_%s_m%02u_t%03u_c%03u.wav",
             root, engine, type[i], midi,
             static_cast<unsigned>(timbre == 32767 ? 100 : timbre * 100u / 32768u),
             static_cast<unsigned>(color == 32767 ? 100 : color * 100u / 32768u));
    if (!OpenWav(path[i], &file[i])) {
      if (file[0]) fclose(file[0]);
      if (file[1]) fclose(file[1]);
      return false;
    }
  }
  braids::InhrDsp inhr_original;
  braids::FmbsDsp fmbs_original;
  braids_prototype::Inhr20Dsp inhr_variant;
  braids_prototype::Fmbs20Dsp fmbs_variant;
  if (inhr) {
    inhr_original.Init(); inhr_variant.Init();
  } else {
    fmbs_original.Init(); fmbs_variant.Init();
  }
  const uint32_t increment = Increment(midi);
  int16_t pcm[2][kBlock];
  for (uint32_t pos = 0; pos < kSamples; pos += kBlock) {
    if (inhr) {
      inhr_original.Configure(increment, timbre, color);
      inhr_variant.Configure(increment, timbre, color);
      if (pos == 0) { inhr_original.Trigger(); inhr_variant.Trigger(); }
      inhr_original.Render(pcm[0], kBlock);
      inhr_variant.Render(pcm[1], kBlock);
    } else {
      fmbs_original.SetPitch(increment);
      fmbs_original.SetControls(timbre, color);
      fmbs_variant.SetPitch(increment);
      fmbs_variant.SetControls(timbre, color);
      if (pos == 0) { fmbs_original.Trigger(); fmbs_variant.Trigger(); }
      fmbs_original.Render(pcm[0], kBlock);
      fmbs_variant.Render(pcm[1], kBlock);
    }
    for (uint32_t sample = 0; sample < kBlock; ++sample) {
      Put16(file[0], static_cast<uint16_t>(pcm[0][sample]));
      Put16(file[1], static_cast<uint16_t>(pcm[1][sample]));
    }
  }
  const bool ok = !ferror(file[0]) && !ferror(file[1]);
  fclose(file[0]); fclose(file[1]);
  return ok;
}
}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: render_inhr_fmbs_20 OUTPUT_DIRECTORY\n");
    return 2;
  }
  const uint8_t midi[3] = {36, 60, 84};
  const uint16_t control[3] = {0, 16384, 32767};
  for (int engine = 0; engine < 2; ++engine) {
    for (int note = 0; note < 3; ++note) {
      for (int t = 0; t < 3; ++t) {
        if (!Render(argv[1], engine == 0, midi[note], control[t], 16384)) return 1;
      }
      for (int c = 0; c < 3; ++c) {
        if (c == 1) continue;  // Center scene already rendered above.
        if (!Render(argv[1], engine == 0, midi[note], 16384, control[c])) return 1;
      }
    }
    for (int control = 0; control < 2; ++control) {
      for (int step = 0; step < 2; ++step) {
        const uint16_t value = step == 0 ? 8192 : 24576;
        if (!Render(argv[1], engine == 0, 60,
                    control == 0 ? value : 16384,
                    control == 1 ? value : 16384)) return 1;
      }
    }
  }
  puts("Rendered 38 original/variant pairs from production DSP and offline variants.");
  return 0;
}
