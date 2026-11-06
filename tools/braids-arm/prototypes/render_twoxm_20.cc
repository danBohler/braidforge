// Standalone renderer for the offline 2XM redesign. Not a firmware target.
#include "braids/vintage_2xm.h"
#include "tools/braids-arm/prototypes/twoxm_20_dsp.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace {

const uint32_t kRate = 96000;
const uint32_t kBlock = 24;
const uint32_t kDuration = 1200;  // ms

uint32_t IncrementForMidi(uint8_t midi) {
  const double frequency = 440.0 * pow(2.0, (static_cast<int>(midi) - 69) / 12.0);
  return static_cast<uint32_t>(frequency * 4294967296.0 / kRate + 0.5);
}

void Put16(FILE* f, uint16_t value) {
  fputc(value & 255, f);
  fputc(value >> 8, f);
}

void Put32(FILE* f, uint32_t value) {
  Put16(f, static_cast<uint16_t>(value));
  Put16(f, static_cast<uint16_t>(value >> 16));
}

bool OpenWav(const char* path, FILE** file, uint32_t samples) {
  *file = fopen(path, "wb");
  if (!*file) return false;
  fwrite("RIFF", 1, 4, *file);
  Put32(*file, 36 + samples * 2);
  fwrite("WAVEfmt ", 1, 8, *file);
  Put32(*file, 16);
  Put16(*file, 1);
  Put16(*file, 1);
  Put32(*file, kRate);
  Put32(*file, kRate * 2);
  Put16(*file, 2);
  Put16(*file, 16);
  fwrite("data", 1, 4, *file);
  Put32(*file, samples * 2);
  return !ferror(*file);
}

void WriteSamples(FILE* f, const int16_t* samples, size_t count) {
  for (size_t i = 0; i < count; ++i) Put16(f, static_cast<uint16_t>(samples[i]));
}

enum Engine { kOriginal, kBalanced, kAggressive };

void RenderBlock(Engine engine, void* dsp, int16_t* block, uint32_t midi,
                 uint16_t timbre, uint16_t color) {
  if (engine == kOriginal) {
    braids::Vintage2xmDsp* vintage =
        static_cast<braids::Vintage2xmDsp*>(dsp);
    vintage->SetPitch(IncrementForMidi(static_cast<uint8_t>(midi)));
    vintage->SetControls(timbre, color);
    vintage->Render(block, kBlock);
  } else {
    braids_prototype::Twoxm20Dsp* candidate =
        static_cast<braids_prototype::Twoxm20Dsp*>(dsp);
    candidate->SetPitch(IncrementForMidi(static_cast<uint8_t>(midi)));
    candidate->SetControls(timbre, color);
    candidate->Render(block, kBlock);
  }
}

bool RenderScene(const char* directory, Engine engine, uint8_t midi,
                 uint16_t timbre, uint16_t color, bool fast) {
  const uint32_t samples = kRate * kDuration / 1000;
  char path[512];
  const char* engine_name = engine == kOriginal ? "orig" :
      (engine == kBalanced ? "a_balanced" : "b_aggressive");
  char controls[32];
  if (fast) strcpy(controls, "fast");
  else snprintf(controls, sizeof(controls), "t%02u_c%02u",
      static_cast<unsigned>(timbre * 100 / 32767),
      static_cast<unsigned>(color * 100 / 32767));
  snprintf(path, sizeof(path), "%s/%s_m%02u_%s.wav", directory,
      engine_name, midi, controls);
  FILE* file = NULL;
  if (!OpenWav(path, &file, samples)) return false;

  braids::Vintage2xmDsp vintage;
  braids_prototype::Twoxm20Dsp balanced(braids_prototype::kVintageBalanced);
  braids_prototype::Twoxm20Dsp aggressive(braids_prototype::kVintageAggressive);
  if (engine == kOriginal) vintage.Init();
  else if (engine == kBalanced) balanced.Init();
  else aggressive.Init();

  int16_t block[kBlock];
  for (uint32_t pos = 0; pos < samples; pos += kBlock) {
    uint16_t t = timbre;
    uint16_t c = color;
    if (fast) {
      const uint32_t segment = (pos / kBlock) & 1;
      t = segment ? 32767 : 0;
      c = segment ? 0 : 32767;
    }
    RenderBlock(engine,
        engine == kOriginal ? static_cast<void*>(&vintage) :
        (engine == kBalanced ? static_cast<void*>(&balanced) :
                               static_cast<void*>(&aggressive)),
        block, midi, t, c);
    WriteSamples(file, block, kBlock);
  }
  const bool good = !ferror(file);
  fclose(file);
  return good;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: render_twoxm_20 OUTPUT_DIRECTORY\n");
    return 2;
  }
  const char* directory = argv[1];
  const uint16_t controls[3] = { 0, 16384, 32767 };
  const uint8_t notes[3] = { 36, 60, 84 };
  for (uint8_t engine = 0; engine < 3; ++engine) {
    for (uint8_t n = 0; n < 3; ++n) {
      for (uint8_t t = 0; t < 3; ++t) {
        for (uint8_t c = 0; c < 3; ++c) {
          if (!RenderScene(directory, static_cast<Engine>(engine), notes[n],
                          controls[t], controls[c], false)) return 1;
        }
      }
    }
    if (!RenderScene(directory, static_cast<Engine>(engine), 60,
                     0, 0, true)) return 1;
  }
  return 0;
}
