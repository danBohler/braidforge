// Standalone ZDRV comparison renderer. Never linked into Braids firmware.
#include "braids/digital_oscillator.h"
#include "tools/braids-arm/prototypes/zdrv_20_dsp.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace {

const uint32_t kRate = 96000;
const uint32_t kBlock = 24;
const uint32_t kSamples = kRate;  // One second per scene.
static braids::DigitalOscillator production;

void Put16(FILE* f, uint16_t value) {
  fputc(value & 255, f);
  fputc(value >> 8, f);
}

void Put32(FILE* f, uint32_t value) {
  Put16(f, static_cast<uint16_t>(value));
  Put16(f, static_cast<uint16_t>(value >> 16));
}

bool OpenWav(const char* path, FILE** f) {
  *f = fopen(path, "wb");
  if (!*f) return false;
  fwrite("RIFF", 1, 4, *f);
  Put32(*f, 36 + kSamples * 2);
  fwrite("WAVEfmt ", 1, 8, *f);
  Put32(*f, 16);
  Put16(*f, 1);
  Put16(*f, 1);
  Put32(*f, kRate);
  Put32(*f, kRate * 2);
  Put16(*f, 2);
  Put16(*f, 16);
  fwrite("data", 1, 4, *f);
  Put32(*f, kSamples * 2);
  return !ferror(*f);
}

bool RenderScene(const char* directory, uint8_t midi, uint16_t timbre,
                 uint16_t color, bool fast) {
  char suffix[40];
  if (fast) {
    snprintf(suffix, sizeof(suffix), "m%02u_fast", midi);
  } else {
    snprintf(suffix, sizeof(suffix), "m%02u_t%02u_c%02u", midi,
             static_cast<unsigned>(timbre * 100u / 32767u),
             static_cast<unsigned>(color * 100u / 32767u));
  }
  char path[3][512];
  const char* names[3] = {"orig", "a_peak", "b_industrial"};
  FILE* files[3] = {NULL, NULL, NULL};
  for (unsigned i = 0; i < 3; ++i) {
    snprintf(path[i], sizeof(path[i]), "%s/%s_%s.wav", directory,
             names[i], suffix);
    if (!OpenWav(path[i], &files[i])) {
      for (unsigned j = 0; j < 3; ++j) if (files[j]) fclose(files[j]);
      return false;
    }
  }

  production.Init();
  production.set_shape(braids::OSC_SHAPE_DIGITAL_FILTER_PK);
  braids_prototype::Zdrv20Dsp mirror(braids_prototype::kZdrvMirror);
  braids_prototype::Zdrv20Dsp peak(braids_prototype::kZdrvPeakDrive);
  braids_prototype::Zdrv20Dsp industrial(braids_prototype::kZdrvIndustrialPhase);
  uint8_t sync[kBlock] = {0};
  int16_t samples[4][kBlock];
  for (uint32_t pos = 0; pos < kSamples; pos += kBlock) {
    const uint16_t t = fast ? ((pos / kBlock) & 1 ? 32767 : 0) : timbre;
    const uint16_t c = fast ? ((pos / kBlock) & 1 ? 0 : 32767) : color;
    production.set_pitch(midi * 128);
    production.set_parameters(t, c);
    mirror.SetPitch(midi * 128);
    mirror.SetControls(t, c);
    peak.SetPitch(midi * 128);
    peak.SetControls(t, c);
    industrial.SetPitch(midi * 128);
    industrial.SetControls(t, c);
    production.Render(sync, samples[0], kBlock);
    mirror.Render(samples[1], kBlock);
    peak.Render(samples[2], kBlock);
    industrial.Render(samples[3], kBlock);
    for (size_t i = 0; i < kBlock; ++i) {
      if (samples[0][i] != samples[1][i]) {
        fprintf(stderr, "baseline mirror mismatch %s at sample %lu: %d != %d\n",
                suffix, static_cast<unsigned long>(pos + i),
                samples[0][i], samples[1][i]);
        for (unsigned j = 0; j < 3; ++j) fclose(files[j]);
        return false;
      }
      Put16(files[0], static_cast<uint16_t>(samples[0][i]));
      Put16(files[1], static_cast<uint16_t>(samples[2][i]));
      Put16(files[2], static_cast<uint16_t>(samples[3][i]));
    }
  }
  bool good = true;
  for (unsigned j = 0; j < 3; ++j) {
    if (ferror(files[j])) good = false;
    fclose(files[j]);
  }
  return good;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: render_zdrv_20 OUTPUT_DIRECTORY\n");
    return 2;
  }
  const uint8_t notes[3] = {36, 60, 84};
  const uint16_t timbres[3] = {0, 16384, 32767};
  const uint16_t colors[5] = {0, 8192, 16384, 24576, 32767};
  for (size_t n = 0; n < 3; ++n) {
    for (size_t t = 0; t < 3; ++t) {
      for (size_t c = 0; c < 5; ++c) {
        if (!RenderScene(argv[1], notes[n], timbres[t], colors[c], false))
          return 1;
      }
    }
  }
  if (!RenderScene(argv[1], 60, 0, 32767, true)) return 1;
  puts("ZDRV production and offline mirror matched for every rendered sample.");
  return 0;
}
