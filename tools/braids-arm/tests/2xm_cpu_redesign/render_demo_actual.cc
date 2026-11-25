#include <cmath>
#include <cstdint>
#include <cstdio>
#include "braids/vintage_2xm.h"

int main() {
  const int sample_rate = 96000;
  const int block_size = 24;
  const int total_seconds = 10;
  const int notes[] = {36, 48, 60, 72};
  braids::Vintage2xmDsp osc;
  osc.Init();
  int16_t block[block_size];
  for (int frame = 0; frame < sample_rate * total_seconds; frame += block_size) {
    const double seconds = static_cast<double>(frame) / sample_rate;
    int note;
    double timbre;
    double color;
    if (seconds < 4.0) {
      note = notes[static_cast<int>(seconds) & 3];
      timbre = seconds / 4.0;
      color = 0.5;
    } else if (seconds < 8.0) {
      note = notes[static_cast<int>(seconds - 4.0) & 3];
      timbre = 0.75;
      color = (seconds - 4.0) / 4.0;
    } else {
      const int step = static_cast<int>((seconds - 8.0) * 8.0);
      note = notes[step & 3];
      const double timbres[] = {0.25, 0.50, 0.75, 1.00};
      const double colors[] = {0.25, 0.75, 0.50, 1.00};
      timbre = timbres[step & 3];
      color = colors[(step >> 1) & 3];
    }
    const double hz = 440.0 * std::pow(2.0, (note - 69) / 12.0);
    const uint32_t increment = static_cast<uint32_t>(
        std::llround(hz * 4294967296.0 / sample_rate));
    osc.SetControls(static_cast<uint16_t>(std::lround(timbre * 32767.0)),
                    static_cast<uint16_t>(std::lround(color * 32767.0)));
    osc.SetPitch(increment);
    osc.Render(block, block_size);
    if (std::fwrite(block, sizeof(block), 1, stdout) != 1) return 1;
  }
  return 0;
}
