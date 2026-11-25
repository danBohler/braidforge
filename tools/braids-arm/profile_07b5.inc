#include "braids/profile_07b5.h"

#ifdef BRAIDS_PROFILE_07B5
#include <stm32f10x_conf.h>

namespace braids {
namespace profile_07b5 {
volatile Report report;
namespace {
const uint32_t kMagic = 0x42354250UL;
const uint32_t kResetRequest = 0x42355253UL;
uint32_t* painted_end;
uint32_t irq_block_cycles;
uint8_t irq_samples;
volatile uint32_t* const dwt_ctrl = reinterpret_cast<volatile uint32_t*>(0xe0001000UL);
volatile uint32_t* const dwt_cyccnt = reinterpret_cast<volatile uint32_t*>(0xe0001004UL);
extern "C" uint32_t _sstack;
extern "C" uint32_t _estack;

Category CategoryFor(uint8_t shape) {
  if (report.previous_shape != shape) return kShapeChange;
  return shape == 50 ? k2xm : shape == 40 ? kWtx4Control : kOriginal;
}
void ClearStats() {
  for (uint8_t i = 0; i < kCategoryCount; ++i) {
    report.cycles[i].count = report.cycles[i].sum_lo = 0;
    report.cycles[i].sum_hi = report.cycles[i].maximum = report.cycles[i].over_budget = 0;
    report.dsp_cycles[i].count = report.dsp_cycles[i].sum_lo = 0;
    report.dsp_cycles[i].sum_hi = report.dsp_cycles[i].maximum =
        report.dsp_cycles[i].over_budget = 0;
    report.maximum_shape[i] = 0xffffffffUL;
  }
  report.previous_shape = report.last_shape = 0xffffffffUL;
  report.irq_block_count = report.irq_block_sum_lo = 0;
  report.irq_block_sum_hi = report.irq_block_maximum = 0;
  irq_block_cycles = 0;
  irq_samples = 0;
}
void Record(volatile CycleStats& stats, uint32_t cycles) {
  if (stats.count != 0xffffffffUL) ++stats.count;
  const uint32_t old = stats.sum_lo;
  stats.sum_lo = old + cycles;
  if (stats.sum_lo < old) ++stats.sum_hi;
  if (cycles > stats.maximum) stats.maximum = cycles;
  if (cycles > kBudgetCycles && stats.over_budget != 0xffffffffUL) ++stats.over_budget;
}
}  // namespace

uint32_t PaintRange(uint32_t* low, uint32_t* high, uint32_t* sp) {
  if (!low || !high || !sp || low >= high || sp < low + 16 || sp > high) return 0;
  uint32_t* end = sp - 16;  // Keep 64 bytes below current MSP untouched.
  for (volatile uint32_t* p = low; p < end; ++p) *p = 0xb5a5b5a5UL;
  return static_cast<uint32_t>(end - low) * 4;
}
uint32_t DeepestTouched(const uint32_t* low, const uint32_t* high, const uint32_t* end) {
  if (!low || !high || !end || low >= high || end < low || end > high) return 0;
  for (const volatile uint32_t* p = low; p < end; ++p)
    if (*p != 0xb5a5b5a5UL) return static_cast<uint32_t>(high - p) * 4;
  return static_cast<uint32_t>(high - end) * 4;
}
void Initialize() {
  report.magic = kMagic; report.version = 2; report.counter_available = 0;
  report.counter_read_cost = report.marker_overhead = 0;
  report.budget_cycles = kBudgetCycles; report.underruns = 0;
  report.stack_reserved_bytes = report.stack_painted_bytes = 0;
  report.stack_deepest_touched_bytes = report.stack_low_guard_intact = 0;
  report.minimum_sampled_msp = 0xffffffffUL; report.reset_request = 0;
  ClearStats();
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA;
  *dwt_ctrl |= 1UL; *dwt_cyccnt = 0;
  uint32_t first = *dwt_cyccnt, last = first;
  for (uint8_t i = 0; i < 16; ++i) last = *dwt_cyccnt;
  report.counter_available = ((*dwt_ctrl & 1UL) && last != first);
  uint32_t a = *dwt_cyccnt, b = *dwt_cyccnt;
  report.counter_read_cost = b - a;
  uint32_t min_pair = 0xffffffffUL;
  for (uint8_t i = 0; i < 16; ++i) {
    const uint32_t start = BeginBlock();
    const uint32_t elapsed = *dwt_cyccnt - start;
    if (elapsed < min_pair) min_pair = elapsed;
  }
  report.marker_overhead = min_pair;
  ClearStats();

  uint32_t* low = &_sstack; uint32_t* high = &_estack;
  const uint32_t sp = __get_MSP();
  report.stack_reserved_bytes = static_cast<uint32_t>(high - low) * 4;
  if (sp >= reinterpret_cast<uint32_t>(low) && sp <= reinterpret_cast<uint32_t>(high) &&
      report.stack_reserved_bytes == 1024) {
    report.stack_painted_bytes = PaintRange(low, high, reinterpret_cast<uint32_t*>(sp));
    painted_end = low + report.stack_painted_bytes / 4;
    report.stack_low_guard_intact = report.stack_painted_bytes >= 32;
    report.stack_deepest_touched_bytes = DeepestTouched(low, high, painted_end);
    report.minimum_sampled_msp = sp;
  }
}
uint32_t BeginBlock() { __asm__ volatile ("" ::: "memory"); return *dwt_cyccnt; }
void EndBlock(uint32_t start, uint8_t shape) {
  __asm__ volatile ("" ::: "memory");
  const uint32_t elapsed = *dwt_cyccnt - start;
  const Category category = CategoryFor(shape);
  report.last_shape = shape; report.previous_shape = shape;
  if (report.counter_available) {
    if (elapsed > report.cycles[category].maximum)
      report.maximum_shape[category] = shape;
    Record(report.cycles[category], elapsed);
  }
}
uint32_t BeginDsp() { __asm__ volatile ("" ::: "memory"); return *dwt_cyccnt; }
void EndDsp(uint32_t start, uint8_t shape) {
  __asm__ volatile ("" ::: "memory");
  const uint32_t elapsed = *dwt_cyccnt - start;
  if (report.counter_available) Record(report.dsp_cycles[CategoryFor(shape)], elapsed);
}
uint32_t BeginIrq() { return *dwt_cyccnt; }
void EndIrq(uint32_t start) {
  if (!report.counter_available) return;
  irq_block_cycles += *dwt_cyccnt - start;
  if (++irq_samples == 24) {
    if (report.irq_block_count != 0xffffffffUL) ++report.irq_block_count;
    const uint32_t old = report.irq_block_sum_lo;
    report.irq_block_sum_lo = old + irq_block_cycles;
    if (report.irq_block_sum_lo < old) ++report.irq_block_sum_hi;
    if (irq_block_cycles > report.irq_block_maximum) report.irq_block_maximum = irq_block_cycles;
    irq_block_cycles = 0; irq_samples = 0;
  }
}
void Background(uint32_t milliseconds, uint32_t underruns) {
  if (report.reset_request == kResetRequest) { ClearStats(); report.reset_request = 0; }
  static uint32_t last_scan;
  if (milliseconds - last_scan < 100) return;
  last_scan = milliseconds; report.underruns = underruns;
  const uint32_t sp = __get_MSP();
  if (sp < report.minimum_sampled_msp) report.minimum_sampled_msp = sp;
  if (!painted_end) return;
  const uint32_t touched = DeepestTouched(&_sstack, &_estack, painted_end);
  if (touched > report.stack_deepest_touched_bytes) report.stack_deepest_touched_bytes = touched;
  bool intact = true;
  const uint32_t* const low = &_sstack;
  for (uint8_t i = 0; i < 8; ++i) if (low[i] != 0xb5a5b5a5UL) intact = false;
  report.stack_low_guard_intact = intact;
}
}  // namespace profile_07b5
}  // namespace braids
#endif
