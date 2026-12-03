// Private three-root PCM/IMA player, 24 kHz source, 96 kHz output. No body loops.
#ifndef BRAIDS_EBSM_MULTIROOT_ENGINE_H_
#define BRAIDS_EBSM_MULTIROOT_ENGINE_H_
#include <stdint.h>
#include <stddef.h>
namespace braids_sample_prototype {
struct EbsmFxCoefficients;
class EbmbSampleEngine {
 public:
 EbmbSampleEngine(){Init();}
 void Init(); void Trigger(); void SetPitchIncrement(uint32_t);
 void SetControls(uint16_t,uint16_t); void SetHybrid(bool){}
 void Render(int16_t*,size_t);
 private:
 int Fx(int,const EbsmFxCoefficients&); int Coarse(); void UpdateStep();
 uint32_t inc_,step_,phase_,cursor_;
 int predictor_,index_,a_,b_,root_,low_,band_,color_lp_,coef_,damp_,alpha_;
 uint16_t t_,c_; bool trigger_pending_,coeff_dirty_;
 int16_t previous_raw_;
 int last_raw_,aa_mix_,coarse_index_;
 int16_t coarse_a_,coarse_b_,effects_previous_;
}; }
#endif
