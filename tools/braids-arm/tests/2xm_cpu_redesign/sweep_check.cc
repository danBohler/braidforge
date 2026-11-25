#include <cmath>
#include <cstdint>
#include <cstdio>
#include "braids/vintage_2xm.h"

int main() {
  const int notes[] = {36, 48, 60, 72, 84};
  const int timbres[] = {0, 10, 20, 25, 30, 40, 50, 60, 75, 90, 100};
  const int colors[] = {0, 20, 40, 60, 80, 100};
  int silent = 0;
  int clipped = 0;
  double minimum_rms = 1e30;
  int maximum_peak = 0;
  int16_t block[24];
  for (int note : notes) for (int timbre : timbres) for (int color : colors) {
    braids::Vintage2xmDsp osc;
    osc.Init();
    const double hz = 440.0 * std::pow(2.0, (note - 69) / 12.0);
    const uint32_t increment = static_cast<uint32_t>(
        std::llround(hz * 4294967296.0 / 96000.0));
    double energy = 0.0;
    int peak = 0;
    for (int frame = 0; frame < 4800; frame += 24) {
      osc.SetControls(static_cast<uint16_t>((32767 * timbre + 50) / 100),
                      static_cast<uint16_t>((32767 * color + 50) / 100));
      osc.SetPitch(increment);
      osc.Render(block, 24);
      for (int i = 0; i < 24; ++i) {
        const int sample = block[i];
        energy += static_cast<double>(sample) * sample;
        const int absolute = sample < 0 ? -sample : sample;
        if (absolute > peak) peak = absolute;
        if (absolute >= 32767) ++clipped;
      }
    }
    const double rms = std::sqrt(energy / 4800.0);
    if (rms < 1.0) ++silent;
    if (rms < minimum_rms) minimum_rms = rms;
    if (peak > maximum_peak) maximum_peak = peak;
  }
  std::printf("combinations=330 silent=%d clipped_samples=%d min_rms=%.3f max_peak=%d\n",
              silent, clipped, minimum_rms, maximum_peak);
  return silent || clipped ? 1 : 0;
}
