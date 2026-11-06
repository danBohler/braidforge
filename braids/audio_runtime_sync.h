// Small single-core handoff primitives shared by the main loop and TIM1.
#ifndef BRAIDS_AUDIO_RUNTIME_SYNC_H_
#define BRAIDS_AUDIO_RUNTIME_SYNC_H_

#include <stdint.h>

namespace braids {

// Producers may run in thread mode or in TIM1. Both only post by storing 1.
// The sole consumer is the highest-priority TIM1 handler, where its read and
// clear cannot be interleaved with thread mode on this single-core MCU.
class TriggerEventLatch {
 public:
  TriggerEventLatch() : pending_(0) { }

  void Post() { pending_ = 1; }

  bool ConsumeFromTim1() {
    const uint8_t pending = pending_;
    pending_ = 0;
    return pending != 0;
  }

  // Alternative consumer for a main-loop latch posted by TIM1. The brief
  // critical section prevents an ISR post between the read and clear.
  bool ConsumeFromMain() {
#if defined(__arm__) || defined(__thumb__)
    uint32_t state;
    __asm volatile("mrs %0, primask\n\tcpsid i" : "=r" (state) :: "memory");
#endif
    const uint8_t pending = pending_;
    pending_ = 0;
#if defined(__arm__) || defined(__thumb__)
    if (!(state & 1)) __asm volatile("cpsie i" ::: "memory");
#endif
    return pending != 0;
  }

  // Call only while TIM1 is disabled and its pending IRQ has been cleared.
  void ClearWhileTim1Parked() { pending_ = 0; }

 private:
  volatile uint8_t pending_;
};

// Settings are edited in thread mode. TIM1 reads this byte-sized published
// copy instead of reaching into the mutable SettingsData structure.
class TriggerDelaySnapshot {
 public:
  TriggerDelaySnapshot() : value_(0) { }
  void Publish(uint8_t value) { value_ = value; }
  uint8_t ReadFromTim1() const { return value_; }

 private:
  volatile uint8_t value_;
};

// Applied to completed render blocks, never in TIM1. An empty slot reaches
// exact digital zero in 128 samples; the first edited SHAPE fades back in.
class AudioOutputGate {
 public:
  AudioOutputGate() : gain_(32768) { }

  int16_t Process(int16_t sample, bool muted) {
    if (!muted && gain_ == 32768) return sample;
    if (muted && gain_ == 0) return 0;
    if (muted) {
      gain_ = gain_ > 256 ? gain_ - 256 : 0;
    } else {
      gain_ = gain_ < 32512 ? gain_ + 256 : 32768;
    }
    return static_cast<int16_t>(
        (static_cast<int32_t>(sample) * gain_) / 32768);
  }

  uint16_t gain() const { return gain_; }

 private:
  uint16_t gain_;
};

// Per-block sequence tags make buffer ownership explicit. A reader accepts a
// buffer only when its tag matches the exact playback sequence. A buffer is
// invalidated before the producer writes and published only after completion.
class AudioBlockTracker {
 public:
  enum { kBlockCount = 4 };

  AudioBlockTracker() { Initialize(); }

  void Initialize() {
    playback_sequence_ = 2;
    render_sequence_ = 4;
    playback_block_ = 2;
    playback_ready_ = false;
    underrun_count_ = 0;
    for (uint8_t i = 0; i < kBlockCount; ++i) {
      ready_[i] = 0;
      sequence_[i] = 0;
    }
    // Startup begins with two intentional silent blocks in slots 2 and 3.
    sequence_[2] = 2;
    sequence_[3] = 3;
    ready_[2] = 1;
    ready_[3] = 1;
  }

  // Call only while TIM1 is parked. The audio buffers have just been zeroed.
  void ReprimeForRestart() {
    playback_sequence_ = 2;
    render_sequence_ = 4;
    playback_block_ = 2;
    playback_ready_ = false;
    for (uint8_t i = 0; i < kBlockCount; ++i) ready_[i] = 0;
    sequence_[2] = 2;
    sequence_[3] = 3;
    ready_[2] = 1;
    ready_[3] = 1;
  }

  // Skip work already missed by playback. Never start writing the block that
  // is currently being consumed; the sequence tag also rejects late results.
  bool BeginRender(uint8_t* block) {
    if (!block) return false;

    // Avoid masking interrupts in the common full-ring case. Playback can
    // advance just after this hint; then this attempt may yield one loop and
    // the serialized check below will retry on the next main-loop pass.
    const uint32_t observed_distance = render_sequence_ - playback_sequence_;
    if (observed_distance >= kBlockCount &&
        observed_distance < 0x80000000UL) return false;

    // Playback can cross a block boundary between reading its sequence and
    // invalidating the chosen slot. Mask interrupts for this short reservation
    // so the ISR cannot start consuming a block just as the renderer claims it.
    const uint32_t interrupt_state = LockInterrupts();
    uint32_t distance = render_sequence_ - playback_sequence_;
    if (distance == 0 || distance >= 0x80000000UL) {
      render_sequence_ = playback_sequence_ + 1;
      distance = 1;
    }
    if (distance >= kBlockCount) {
      UnlockInterrupts(interrupt_state);
      return false;
    }
    const uint8_t target = static_cast<uint8_t>(render_sequence_ & 3);
    ready_[target] = 0;
    MemoryBarrier();
    *block = target;
    UnlockInterrupts(interrupt_state);
    return true;
  }

  void CompleteRender() {
    const uint8_t target = static_cast<uint8_t>(render_sequence_ & 3);
    sequence_[target] = render_sequence_;
    MemoryBarrier();
    ready_[target] = 1;
    ++render_sequence_;
  }

  // Call once at the start of each playback block, before reading its samples.
  bool BeginPlaybackBlock() {
    const uint32_t expected = playback_sequence_;
    const uint8_t block = static_cast<uint8_t>(expected & 3);
    const bool published = ready_[block] != 0;
    MemoryBarrier();
    playback_ready_ = published && sequence_[block] == expected;
    if (!playback_ready_ && underrun_count_ != 0xffffffffUL) {
      ++underrun_count_;
    }
    return playback_ready_;
  }

  void AdvancePlaybackBlock() {
    ++playback_sequence_;
    playback_block_ = static_cast<uint8_t>(playback_sequence_ & 3);
  }

  // Used after SAVE's simulated audio park, after two blocks have been primed.
  void StartAtEarliestPreparedBlock() {
    playback_sequence_ = render_sequence_ - 2;
    playback_block_ = static_cast<uint8_t>(playback_sequence_ & 3);
    playback_ready_ = false;
  }

  uint8_t playback_block() const { return playback_block_; }
  bool playback_ready() const { return playback_ready_; }
  uint32_t underrun_count() const { return underrun_count_; }

 private:
  static uint32_t LockInterrupts() {
#if defined(__arm__) || defined(__thumb__)
    uint32_t state;
    __asm volatile("mrs %0, primask\n\tcpsid i" : "=r" (state) :: "memory");
    return state;
#else
    return 0;
#endif
  }

  static void UnlockInterrupts(uint32_t state) {
#if defined(__arm__) || defined(__thumb__)
    if (!(state & 1)) __asm volatile("cpsie i" ::: "memory");
#else
    (void)state;
#endif
  }

  static void MemoryBarrier() {
#if defined(__arm__) || defined(__thumb__)
    __asm volatile("dmb" ::: "memory");
#else
    __sync_synchronize();
#endif
  }

  volatile uint32_t playback_sequence_;
  uint32_t render_sequence_;
  volatile uint32_t sequence_[kBlockCount];
  volatile uint8_t ready_[kBlockCount];
  volatile uint8_t playback_block_;
  volatile bool playback_ready_;
  volatile uint32_t underrun_count_;
};

}  // namespace braids

#endif  // BRAIDS_AUDIO_RUNTIME_SYNC_H_
