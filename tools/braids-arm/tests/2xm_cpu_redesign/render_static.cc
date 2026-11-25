#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include "braids/vintage_2xm.h"

int main(int argc, char** argv) {
  if (argc != 4) return 2;
  const int midi = std::atoi(argv[1]);
  const int timbre = std::atoi(argv[2]);
  const int color = std::atoi(argv[3]);
  const double hz = 440.0 * std::pow(2.0, (midi - 69) / 12.0);
  const uint32_t increment = static_cast<uint32_t>(
      std::llround(hz * 4294967296.0 / 96000.0));
  braids::Vintage2xmDsp osc;
  osc.Init();
  int16_t pcm[24];
  for (int frame = 0; frame < 96000; frame += 24) {
    osc.SetControls(static_cast<uint16_t>(32767 * timbre / 100),
                    static_cast<uint16_t>(32767 * color / 100));
    osc.SetPitch(increment);
    osc.Render(pcm, 24);
    if (std::fwrite(pcm, sizeof(pcm), 1, stdout) != 1) return 1;
  }
  return 0;
}
