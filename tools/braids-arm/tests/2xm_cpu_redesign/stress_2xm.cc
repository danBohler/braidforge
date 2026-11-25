#include <cmath>
#include <cstdint>
#include <cstdio>
#include "braids/vintage_2xm.h"

int main() {
  braids::Vintage2xmDsp osc;
  osc.Init();
  uint32_t rng = 0x4d3a92e1;
  int peak = 0, clipped = 0, maximum_jump = 0, previous = 0;
  int16_t output[25];
  for (int block = 0; block < 40000; ++block) {
    rng = rng * 1664525u + 1013904223u;
    const int midi = 36 + (rng % 49);
    const double hz = 440.0 * std::pow(2.0, (midi - 69) / 12.0);
    const uint32_t increment = static_cast<uint32_t>(
        std::llround(hz * 4294967296.0 / 96000.0));
    const uint16_t timbre = (block & 1) ? 32767 : rng & 32767;
    const uint16_t color = (block & 2) ? 32767 : (rng >> 16) & 32767;
    osc.SetControls(timbre, color);
    osc.SetPitch(increment);
    const size_t size = (block % 3) ? 24 : 25;
    osc.Render(output, size);
    for (size_t i = 0; i < size; ++i) {
      const int sample = output[i];
      const int absolute = sample < 0 ? -sample : sample;
      if (absolute > peak) peak = absolute;
      if (absolute >= 32767) ++clipped;
      int jump = sample - previous;
      if (jump < 0) jump = -jump;
      if (jump > maximum_jump) maximum_jump = jump;
      previous = sample;
    }
  }
  std::printf("peak=%d clipped=%d max_jump=%d\n", peak, clipped, maximum_jump);
  return clipped != 0;
}
