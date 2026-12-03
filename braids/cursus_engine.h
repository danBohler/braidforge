// Private Cursus Alia reconstruction port; see reference/source provenance.
#ifndef BRAIDS_CURSUS_ENGINE_H_
#define BRAIDS_CURSUS_ENGINE_H_
#include <stdint.h>
#include <stddef.h>
#ifndef CURSUS_MODES
#define CURSUS_MODES 3
#endif
namespace braids {
// W/F/D; UI-only volatile mode, intentionally not part of SettingsData/snapshots.
extern volatile uint8_t cursus_mode;
class CursusEngine {
 public:
  void Init();
  void RenderFixed(uint32_t increment96, int16_t timbre, int16_t color,
                   bool trigger, const uint8_t* sync, int16_t* out, size_t size);
  void SetMode(unsigned mode);
  void RequestSync() { pending_sync_ = 1; }
 private:
  void Controls(int16_t timbre,int16_t color);
  void StartJob();
  void Job();
  int32_t Sample();
  int32_t Read(uint32_t phase) const;
  int32_t table_[32],target_[32],work_[32],scratch_[32];
  int32_t center_,width_,structure_,fold_,edge_,threshold_,inverse_;
  int32_t active_threshold_,active_inverse_,previous_y_,dcx_,dcy_;
  int32_t ti_,co_,job_t_,job_c_,done_t_,done_c_;
  int32_t jc_,jw_,js_,ja_,jb_,jy_[6],minimum_,maximum_,scale_;
  uint32_t phase_,increment_;
  int32_t previous_output_,next_output_;
  uint16_t job_index_,stage_,length_,copy_index_,jump_,start_;
  uint8_t mode_,parity_,polarity_,pending_sync_;
};
}
#endif
