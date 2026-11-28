// Private experimental Metal adapter. Original provenance: see reference/basimilus_engine.h.
#ifndef BRAIDS_BASM_ENGINE_H_
#define BRAIDS_BASM_ENGINE_H_
#include <stdint.h>
#include <stddef.h>
namespace plaits {
enum BasimilusModo { BASIMILUS_SKIN=0, BASIMILUS_METAL=1, BASIMILUS_LIQUID=2 };
class BasimilusEngine {
 public:
  void Init(void* unused = NULL);
  void Reset();
  // BASM-only continuous level; independent of the articulation event.
  void set_gate(bool high) { e_[90] = high ? 1 : 0; }
  void RenderFixed(int16_t pitch, uint16_t timbre, uint16_t color,
      bool trigger, int16_t* out, size_t size);
 private:
  void Parametros();
  void PrepareNative();
  int32_t Muestra();
  int16_t Next48();
  struct Operator {
    uint32_t phase,increment,envelope,rate;
    int32_t weight,fm_ratio;
    uint32_t ratio,rate48;
  };
  Operator op_[6];
  int32_t e_[128];
  uint32_t samples_since_trigger_;
  int32_t remainder_ticks_, current_out_, dc_x_q25_, dc_y_q25_;
  int16_t last_, next_;
  bool first_, block_pending_;
  uint8_t half_;
};
}
#endif
