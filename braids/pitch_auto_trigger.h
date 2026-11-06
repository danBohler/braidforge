// Pitch-only articulation for PLK2 and BELL when TSRC is AUTO. This runs once per
// rendered audio block; an external TRIG still uses the ordinary event path.
#ifndef BRAIDS_PITCH_AUTO_TRIGGER_H_
#define BRAIDS_PITCH_AUTO_TRIGGER_H_

#include <stdint.h>

namespace braids {

class PitchAutoTrigger {
 public:
  PitchAutoTrigger() { Reset(); }

  void Reset() {
    initialized_ = false;
    stable_blocks_ = 0;
    cooldown_blocks_ = 0;
    reference_ = 0;
    candidate_ = 0;
  }

  void ExternalTrigger(int32_t pitch) {
    reference_ = candidate_ = pitch;
    stable_blocks_ = 0;
    cooldown_blocks_ = 24;  // 6 ms at 96 kHz / 24 samples.
    initialized_ = true;
  }

  bool Update(int32_t pitch, int32_t candidate_tolerance = 4) {
    if (!initialized_) {
      ExternalTrigger(pitch);
      return false;
    }
    if (cooldown_blocks_) --cooldown_blocks_;
    int32_t distance = pitch - reference_;
    if (distance > -64 && distance < 64) {
      candidate_ = pitch;
      stable_blocks_ = 0;
      return false;
    }
    const int32_t motion = pitch - candidate_;
    if (motion < -candidate_tolerance || motion > candidate_tolerance) {
      candidate_ = pitch;
      stable_blocks_ = 1;
    } else if (stable_blocks_ < 8) {
      ++stable_blocks_;
    }
    if (stable_blocks_ < 8 || cooldown_blocks_) return false;
    ExternalTrigger(pitch);
    return true;
  }

 private:
  int32_t reference_;
  int32_t candidate_;
  uint8_t stable_blocks_;
  uint8_t cooldown_blocks_;
  bool initialized_;
};

}  // namespace braids
#endif  // BRAIDS_PITCH_AUTO_TRIGGER_H_
