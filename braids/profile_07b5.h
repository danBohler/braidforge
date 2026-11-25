// Diagnostic build only. No persistent writes or audio processing changes.
#ifndef BRAIDS_PROFILE_07B5_H_
#define BRAIDS_PROFILE_07B5_H_

#include <stdint.h>

#ifdef BRAIDS_PROFILE_07B5
namespace braids {
namespace profile_07b5 {

enum { kBudgetCycles = 18000, kStackPattern = 0xb5a5b5a5UL };
enum Category { k2xm, kWtx4Control, kOriginal, kShapeChange, kCategoryCount };

struct CycleStats {
  uint32_t count;
  uint32_t sum_lo;
  uint32_t sum_hi;
  uint32_t maximum;
  uint32_t over_budget;
};

// Read this symbol with a debugger while the MCU is halted. Every field is
// 32-bit aligned. sum_hi:sum_lo is a 64-bit sum; divide by count offline.
struct Report {
  uint32_t magic;
  uint32_t version;
  uint32_t counter_available;
  uint32_t counter_read_cost;
  uint32_t marker_overhead;
  uint32_t budget_cycles;
  uint32_t last_shape;
  uint32_t previous_shape;
  uint32_t maximum_shape[kCategoryCount];
  CycleStats cycles[kCategoryCount];
  CycleStats dsp_cycles[kCategoryCount];
  uint32_t underruns;
  uint32_t irq_block_count;
  uint32_t irq_block_sum_lo;
  uint32_t irq_block_sum_hi;
  uint32_t irq_block_maximum;
  uint32_t stack_reserved_bytes;
  uint32_t stack_painted_bytes;
  uint32_t stack_deepest_touched_bytes;
  uint32_t stack_low_guard_intact;
  uint32_t minimum_sampled_msp;
  uint32_t reset_request;
};
typedef char ReportSizeIs252Bytes[(sizeof(Report) == 252) ? 1 : -1];

extern volatile Report report;

void Initialize();
uint32_t BeginBlock();
void EndBlock(uint32_t start, uint8_t shape);
uint32_t BeginDsp();
void EndDsp(uint32_t start, uint8_t shape);
uint32_t BeginIrq();
void EndIrq(uint32_t start);
void Background(uint32_t milliseconds, uint32_t underruns);

// Pure helpers are also exercised by a temporary host test. The caller must
// supply an unused stack range; only [low, current_sp - 64) is painted.
uint32_t PaintRange(uint32_t* low, uint32_t* high, uint32_t* current_sp);
uint32_t DeepestTouched(const uint32_t* low, const uint32_t* high,
                        const uint32_t* painted_end);
void RecordSample(uint8_t shape, uint32_t cycles);

}  // namespace profile_07b5
}  // namespace braids
#endif  // BRAIDS_PROFILE_07B5

#endif  // BRAIDS_PROFILE_07B5_H_
