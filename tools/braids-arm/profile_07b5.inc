#include "braids/profile_07b5.h"

#ifdef BRAIDS_PROFILE_07B5
#ifndef BRAIDS_PROFILE_HOST_TEST
#include <stm32f10x_conf.h>
#endif

namespace braids {
namespace profile_07b5 {

volatile Report report;

namespace {
const uint32_t kMagic = 0x42354250UL;  // "B5BP"
const uint32_t kResetRequest = 0x42355253UL;  // "B5RS"
uint32_t* painted_end;
uint32_t last_scan;

#ifndef BRAIDS_PROFILE_HOST_TEST
volatile uint32_t* const dwt_ctrl =
    reinterpret_cast<volatile uint32_t*>(0xe0001000UL);
volatile uint32_t* const dwt_cyccnt =
    reinterpret_cast<volatile uint32_t*>(0xe0001004UL);
extern "C" uint32_t _sstack;
extern "C" uint32_t _estack;
#endif

void ClearCycleStats() {
  for (uint8_t i = 0; i < kCategoryCount; ++i) {
    report.cycles[i].count = 0;
    report.cycles[i].sum_lo = 0;
    report.cycles[i].sum_hi = 0;
    report.cycles[i].maximum = 0;
    report.cycles[i].over_budget = 0;
    report.maximum_shape[i] = 0xffffffffUL;
  }
  report.previous_shape = 0xffffffffUL;
  report.last_shape = 0xffffffffUL;
}
}  // namespace

uint32_t PaintRange(uint32_t* low, uint32_t* high, uint32_t* current_sp) {
  if (!low || !high || !current_sp || low >= high ||
      current_sp < low + 16 || current_sp > high) return 0;
  // Keep 64 bytes below the current MSP untouched. The active frames are
  // above current_sp; this margin also covers the helper's own call depth.
  uint32_t* const end = current_sp - 16;
  for (volatile uint32_t* p = low; p < end; ++p) *p = kStackPattern;
  return static_cast<uint32_t>(end - low) * 4;
}

uint32_t DeepestTouched(const uint32_t* low, const uint32_t* high,
                        const uint32_t* end) {
  if (!low || !high || !end || low >= high || end < low || end > high) return 0;
  for (const volatile uint32_t* p = low; p < end; ++p) {
    if (*p != kStackPattern) {
      return static_cast<uint32_t>(high - p) * 4;
    }
  }
  // The unpainted area was already in use at arming; it is a lower bound.
  return static_cast<uint32_t>(high - end) * 4;
}

void RecordSample(uint8_t shape, uint32_t cycles) {
  const uint32_t previous = report.previous_shape;
  const Category category = previous != shape ? kShapeChange :
      shape == 48 ? kInhr : shape == 49 ? kFmbs : kOriginal;
  report.previous_shape = shape;
  report.last_shape = shape;
  volatile CycleStats& stats = report.cycles[category];
  if (stats.count != 0xffffffffUL) ++stats.count;
  const uint32_t old_sum = stats.sum_lo;
  stats.sum_lo = old_sum + cycles;
  if (stats.sum_lo < old_sum) ++stats.sum_hi;
  if (cycles > stats.maximum) {
    stats.maximum = cycles;
    report.maximum_shape[category] = shape;
  }
  if (cycles > kBudgetCycles && stats.over_budget != 0xffffffffUL) {
    ++stats.over_budget;
  }
}

void Initialize() {
  report.magic = kMagic;
  report.version = 1;
  report.budget_cycles = kBudgetCycles;
  report.counter_available = 0;
  report.counter_read_cost = 0;
  report.underruns = 0;
  report.stack_reserved_bytes = 0;
  report.stack_painted_bytes = 0;
  report.stack_deepest_touched_bytes = 0;
  report.stack_low_guard_intact = 0;
  report.minimum_sampled_msp = 0xffffffffUL;
  report.reset_request = 0;
  ClearCycleStats();
#ifndef BRAIDS_PROFILE_HOST_TEST
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA;
  *dwt_ctrl |= 1UL;  // CYCCNTENA
  *dwt_cyccnt = 0;
  const uint32_t first = *dwt_cyccnt;
  uint32_t last = first;
  for (uint8_t i = 0; i < 16; ++i) last = *dwt_cyccnt;
  report.counter_available = (*dwt_ctrl & 1UL) && last != first;
  const uint32_t a = *dwt_cyccnt;
  const uint32_t b = *dwt_cyccnt;
  report.counter_read_cost = b - a;

  uint32_t* const low = &_sstack;
  uint32_t* const high = &_estack;
  const uint32_t msp = __get_MSP();
  report.stack_reserved_bytes = static_cast<uint32_t>(high - low) * 4;
  if (msp >= reinterpret_cast<uint32_t>(low) &&
      msp <= reinterpret_cast<uint32_t>(high) &&
      report.stack_reserved_bytes == 1024) {
    report.stack_painted_bytes = PaintRange(
        low, high, reinterpret_cast<uint32_t*>(msp));
    painted_end = low + report.stack_painted_bytes / 4;
    report.stack_low_guard_intact = report.stack_painted_bytes >= 32;
    report.stack_deepest_touched_bytes =
        DeepestTouched(low, high, painted_end);
    report.minimum_sampled_msp = msp;
  }
#endif
}

uint32_t BeginBlock() {
#ifndef BRAIDS_PROFILE_HOST_TEST
  __asm__ volatile ("" ::: "memory");
  return *dwt_cyccnt;
#else
  return 0;
#endif
}

void EndBlock(uint32_t start, uint8_t shape) {
#ifndef BRAIDS_PROFILE_HOST_TEST
  __asm__ volatile ("" ::: "memory");
  const uint32_t elapsed = *dwt_cyccnt - start;
  if (report.counter_available) RecordSample(shape, elapsed);
#else
  (void)start;
  (void)shape;
#endif
}

void Background(uint32_t milliseconds, uint32_t underruns) {
  if (report.reset_request == kResetRequest) {
    ClearCycleStats();
    report.reset_request = 0;
  }
  if (milliseconds - last_scan < 100) return;
  last_scan = milliseconds;
  report.underruns = underruns;
#ifndef BRAIDS_PROFILE_HOST_TEST
  const uint32_t msp = __get_MSP();
  if (msp < report.minimum_sampled_msp) report.minimum_sampled_msp = msp;
  if (!painted_end) return;
  const uint32_t* const low = &_sstack;
  const uint32_t* const high = &_estack;
  const uint32_t touched = DeepestTouched(low, high, painted_end);
  if (touched > report.stack_deepest_touched_bytes) {
    report.stack_deepest_touched_bytes = touched;
  }
  bool intact = true;
  for (uint8_t i = 0; i < 8; ++i) {
    if (low[i] != kStackPattern) intact = false;
  }
  report.stack_low_guard_intact = intact;
#endif
}

}  // namespace profile_07b5
}  // namespace braids
#endif  // BRAIDS_PROFILE_07B5
