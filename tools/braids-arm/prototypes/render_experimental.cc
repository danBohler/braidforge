// Standalone host renderer. Deliberately absent from the Braids makefile.
#include "tools/braids-arm/prototypes/experimental_dsp.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>

namespace {

const uint32_t kRate = 96000;
const uint32_t kSamples = kRate * 4;
const uint32_t kBlock = 24;

void Write16(FILE* file, uint16_t value) {
  fputc(value & 255, file);
  fputc(value >> 8, file);
}

void Write32(FILE* file, uint32_t value) {
  Write16(file, static_cast<uint16_t>(value));
  Write16(file, static_cast<uint16_t>(value >> 16));
}

uint32_t Increment(double frequency) {
  return static_cast<uint32_t>(frequency * 4294967296.0 / kRate + 0.5);
}

bool Render(const char* filename, uint8_t mode, uint8_t variation) {
  FILE* output = fopen(filename, "wb");
  if (!output) return false;
  fwrite("RIFF", 1, 4, output);
  Write32(output, 36 + kSamples * 2);
  fwrite("WAVEfmt ", 1, 8, output);
  Write32(output, 16);
  Write16(output, 1);
  Write16(output, 1);
  Write32(output, kRate);
  Write32(output, kRate * 2);
  Write16(output, 2);
  Write16(output, 16);
  fwrite("data", 1, 4, output);
  Write32(output, kSamples * 2);

  braids_prototype::InhrDsp inhr;
  braids_prototype::FmbsDsp fmbs;
  braids_prototype::Vintage2xmDsp vintage;
  inhr.Init();
  fmbs.Init();
  vintage.Init();
  int16_t block[kBlock];
  uint64_t square_sum = 0;
  uint32_t clipped = 0;
  uint32_t zero_crossings = 0;
  int16_t previous = 0;
  int32_t peak = 0;
  const uint16_t sweep[4] = { 0, 8192, 22000, 32767 };
  const uint16_t color_sweep[4] = { 0, 8192, 22000, 32767 };
  const double pitch = mode == 1 ? 55.0 : 110.0;
  for (uint32_t position = 0; position < kSamples; position += kBlock) {
    const uint32_t segment = position / kRate;
    if (position % kRate == 0) {
      const uint16_t timbre = variation == 0 ? sweep[segment] : 18000;
      const uint16_t color = variation == 1 ? color_sweep[segment] : 20000;
      inhr.SetPitch(Increment(pitch));
      inhr.SetControls(timbre, color);
      inhr.Trigger();
      fmbs.SetPitch(Increment(pitch));
      fmbs.SetControls(timbre, color);
      fmbs.Trigger();
      vintage.SetPitch(Increment(pitch));
      vintage.SetControls(timbre, color);
      vintage.SetHardSync(variation == 0 && segment == 3);
    } else if (position % (kRate / 2) == 0) {
      // Bass retriggers twice per segment; the other models keep ringing.
      fmbs.Trigger();
    }
    if (mode == 0) inhr.Render(block, kBlock);
    if (mode == 1) fmbs.Render(block, kBlock);
    if (mode == 2) vintage.Render(block, kBlock);
    for (uint32_t i = 0; i < kBlock; ++i) {
      const int32_t magnitude = block[i] < 0
          ? -static_cast<int32_t>(block[i]) : block[i];
      if (magnitude > peak) peak = magnitude;
      if (block[i] == 32767 || block[i] == -32768) ++clipped;
      if ((block[i] < 0) != (previous < 0)) ++zero_crossings;
      square_sum += static_cast<int32_t>(block[i]) * block[i];
      previous = block[i];
      Write16(output, static_cast<uint16_t>(block[i]));
    }
  }
  const int error = ferror(output);
  fclose(output);
  if (error) return false;
  const double rms = sqrt(static_cast<double>(square_sum) / kSamples);
  printf("%s peak=%ld rms=%.2f clipped=%lu zero_crossings=%lu\n",
         filename, static_cast<long>(peak), rms,
         static_cast<unsigned long>(clipped),
         static_cast<unsigned long>(zero_crossings));
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 7) {
    fprintf(stderr, "usage: render_experimental INHR_T.wav INHR_C.wav FMBS_T.wav FMBS_C.wav 2XM_T.wav 2XM_C.wav\n");
    return 2;
  }
  for (uint8_t mode = 0; mode < 3; ++mode) {
    if (!Render(argv[mode * 2 + 1], mode, 0) ||
        !Render(argv[mode * 2 + 2], mode, 1)) return 1;
  }
  return 0;
}
