#include "tools/braids-arm/prototypes/ebmb_sample_engine.h"
#include "tools/braids-arm/prototypes/ebsm_multiroot_data.h"
#include "tools/braids-arm/prototypes/ebsm_seek_data.h"
namespace braids_sample_prototype {
struct EbsmFxCoefficients {
 int resonance, acid, metal, t_drive, saturation, color_fold, c_drive, cblend, wet;
};
namespace {
const int8_t deltas[8]={-1,-1,-1,-1,2,4,6,8};
int clamp(int x,int lo,int hi){return x<lo?lo:(x>hi?hi:x);}
int clamp16(int x){return clamp(x,-32768,32767);}
// All per-sample products here have bounded Q15 operands and fit signed 32-bit.
int mul_small(int x,int y){return (x*y)>>15;}
int mul(int x,int y){return (static_cast<int64_t>(x)*y)>>15;}
int fold(int x){unsigned z=static_cast<unsigned>(x+32768)&131071;return static_cast<int>(z<65536?z:131072-z)-32768;}
int mix16(int dry,int wet,int amount){return dry+(((wet-dry)*amount)>>15);}
// Bounded soft knee: no table lookup or division on the 48 kHz path.
int softclip(int x){
 if(x>24576)return 24576+((x-24576)>>3);
 if(x<-24576)return -24576-((-24576-x)>>3);
 return x;
}
}
void EbmbSampleEngine::Init(){inc_=0;step_=0;root_=0;t_=c_=0;coef_=damp_=alpha_=0;phase_=kSamples<<16;cursor_=kSamples+2;predictor_=index_=a_=b_=low_=band_=color_lp_=0;trigger_pending_=false;coeff_dirty_=true;last_raw_=previous_raw_=0;aa_mix_=32;coarse_index_=-1;coarse_a_=coarse_b_=effects_previous_=0;}
void EbmbSampleEngine::UpdateStep(){const uint32_t scale[3]={24047558,12023779,6011890};step_=static_cast<uint64_t>(inc_)*scale[root_]>>32;}
void EbmbSampleEngine::SetPitchIncrement(uint32_t inc){if(inc_==inc)return;inc_=inc;UpdateStep();coeff_dirty_=true;}
void EbmbSampleEngine::SetControls(uint16_t t,uint16_t c){
 t_=t<=64?0:(t>32767?32767:t);
 c_=c<=64?0:(c>32767?32767:c);
}
// Keep decoder state in registers through the source pass; only one writeback.
namespace {
__attribute__((always_inline)) inline int DecodeOne(const uint8_t* root,unsigned& cursor,int& predictor,int& index){
 unsigned k=cursor++;if(k>=kSamples)return 0;unsigned packed=root[k>>1],n=k&1?packed&15:packed>>4;
 int d=ebsm_delta[index][n&7];
 predictor=clamp(predictor+((n&8)?-d:d),-32768,32767);index=clamp(index+deltas[n&7],0,88);return predictor;
}
}
// Articulation is deferred until Render: MacroOscillator supplies the new pitch first.
void EbmbSampleEngine::Trigger(){trigger_pending_=true;}
__attribute__((noinline)) int EbmbSampleEngine::Fx(int x,const EbsmFxCoefficients& f){
 if(f.resonance){
  int high=x-low_-mul(damp_,band_);
  band_=clamp(band_+mul(coef_,high),-262144,262144);
  low_=clamp(low_+mul(coef_,band_),-262144,262144);
  x=mix16(clamp16(x),clamp16(low_+band_),f.resonance);
 }
 int base=clamp16(x),timbre=base,color=base;
 if(f.acid){
  timbre=mix16(timbre,softclip(timbre+mul_small(timbre,f.t_drive)),f.acid);
 }
 if(f.metal){
  timbre=mix16(timbre,fold(timbre+mul_small(timbre,f.t_drive)),f.metal);
 }
 if(f.saturation){
  color=mix16(color,softclip(color+mul_small(color,f.c_drive)),f.saturation);
 }
 if(f.color_fold){
  color=mix16(color,fold(color+mul_small(color,f.c_drive)),f.color_fold);
 }
 x=mix16(timbre,color,f.cblend);
 // The wet path alone is DC blocked; the original bass transient remains dry.
 color_lp_+=mul_small(43,x-color_lp_);
 return clamp16(x-color_lp_);
}
namespace {
__attribute__((always_inline)) inline int Expand(unsigned u){u=(~u)&255;int x=((u&15)*8+132)<<((u>>4)&7);x-=132;return (u&128)?-x:x;}
}
int EbmbSampleEngine::Coarse(){unsigned shift=6-root_,k=phase_>>(16+shift),f=(phase_>>shift)&65535;
 if(static_cast<int>(k)!=coarse_index_){const uint8_t* p=ebsm_antialias[root_]+k;
  coarse_a_=(coarse_index_>=0 && static_cast<int>(k)==coarse_index_+1)?coarse_b_:Expand(p[0]);coarse_b_=Expand(p[1]);coarse_index_=k;
 }
 return coarse_a_+((static_cast<int64_t>(coarse_b_-coarse_a_)*f)>>16);
}
void EbmbSampleEngine::Render(int16_t* out,size_t n){
 const bool trigger=trigger_pending_;
 if(trigger){
  root_=inc_>8276635u?2:(inc_>4138318u?1:0);UpdateStep();
  phase_=cursor_=0;predictor_=index_=low_=band_=color_lp_=last_raw_=previous_raw_=effects_previous_=0;aa_mix_=32;coarse_index_=-1;trigger_pending_=false;
  alpha_=static_cast<int>(static_cast<unsigned>(t_)|(static_cast<unsigned>(c_)<<16));
 }
 unsigned cursor=cursor_;int predictor=predictor_,index=index_,a=a_,b=b_;
 const uint8_t* root=kRoots[root_];
 if(trigger){a=DecodeOne(root,cursor,predictor,index);b=DecodeOne(root,cursor,predictor,index);}
 const uint32_t end=kSamples<<16;
 uint32_t active_mask=0;
 // Independent source pass, reusing caller PCM storage instead of allocating a cache.
 for(size_t i=0;i<n;++i){
  const unsigned j=phase_>>16;int x=0;
  if(j<kSamples){
   if(i<32)active_mask|=1u<<i;
   bool exact=step_<=270336u;
   if(exact && j+2>cursor+5){
    unsigned k=(j+1)>>8;if(k>=29)k=28;unsigned pos=k<<8;
    if(pos>cursor){const uint8_t* p=ebsm_checkpoints[root_]+3*k;predictor=static_cast<int16_t>(unsigned(p[0])|(unsigned(p[1])<<8));index=p[2];cursor=pos;b=predictor;}
   }
   exact=exact && j+2<=cursor+5;
   if(exact){
    while(cursor<j+2){a=b;b=DecodeOne(root,cursor,predictor,index);}
    x=a+((static_cast<int64_t>(b-a)*(phase_&65535))>>16);
   }else x=Coarse();
   // One source route per output. Fade from the last rendered value on a route
   // change; never compute the expensive exact and filtered readers together.
   int progress=aa_mix_;const bool coarse=!exact;
   if((progress<0)!=coarse){last_raw_=previous_raw_;progress=0;}
   else if(progress<0)progress=-progress;
   if(progress<32){++progress;x=last_raw_+(((x-last_raw_)*progress)>>5);}
   aa_mix_=coarse?-progress:progress;previous_raw_=x;
   if(kSamples-j<=72)x=x*static_cast<int>(kSamples-j)/72;
  }
  out[i]=x;
  if(phase_<end)phase_=step_>end-phase_?end:phase_+step_;
 }
 cursor_=cursor;predictor_=predictor;index_=index;a_=a;b_=b;
 // Zero/zero is the unprocessed reference: bypass the 48 kHz effect path so
 // the original bass and 96 kHz transients remain intact.
 if(!t_&&!c_&&!alpha_){
  low_=band_=color_lp_=0;
  if(n)effects_previous_=out[n-1];
  return;
 }
 // Smooth CV over at most 2 ms while a note sounds. A new trigger begins
 // with the selected controls, preserving its original attack articulation.
 unsigned packed=static_cast<unsigned>(alpha_);
 int t=packed&65535,c=packed>>16;
 t+=clamp(static_cast<int>(t_)-t,-4096,4096);
 c+=clamp(static_cast<int>(c_)-c,-4096,4096);
 alpha_=static_cast<int>(static_cast<unsigned>(t)|(static_cast<unsigned>(c)<<16));
 if(t){
  const uint32_t fq=static_cast<uint64_t>(inc_)*96000u>>16;
  unsigned center=static_cast<uint64_t>(fq)*(65536u+8u*t)>>31;
  if(center>8000)center=8000;
  int q=center*102944u/48000;
  coef_=2*q-mul(mul(q,q),q)/3;
  static const uint16_t damping[5]={19275,12131,8857,6976,5744};
  unsigned k=static_cast<unsigned>(t)>>13;
  damp_=damping[k]+(((static_cast<int>(damping[k+1])-damping[k])*(t&8191))>>13);
 }
 const EbsmFxCoefficients f={
   t>>2,
   clamp((t-8192)*2,0,32767),
   clamp((t-16384)*2,0,32767),
   t>>1,
   clamp(c*2,0,32767),
   clamp((c-16384)*2,0,32767),
   c,
   c?static_cast<int>((static_cast<unsigned>(c)*32767u)/(t+c)):0,
   (t>c?t:c)*3>>2
 };
 // Run the nonlinear effects at 48 kHz. The source reader and pitch remain 96 kHz.
 int previous=effects_previous_;
 for(size_t i=0;i<n;i+=2){
  unsigned valid=static_cast<unsigned>((active_mask>>i)&3u);
  if(!valid){
   low_=band_=color_lp_=previous=0;out[i]=0;if(i+1<n)out[i+1]=0;continue;
  }
  int x0=(valid&1u)?out[i]:0;int x1=(i+1<n && (valid&2u))?out[i+1]:0;
  int y=Fx((x0+x1)/2,f);
  out[i]=static_cast<int16_t>((valid&1u)?mix16(x0,(previous+y)/2,f.wet):0);
  if(i+1<n)out[i+1]=static_cast<int16_t>((valid&2u)?mix16(x1,y,f.wet):0);
  if(valid==3u)previous=y;else low_=band_=color_lp_=previous=0;
 }
 effects_previous_=static_cast<int16_t>(previous);
}
}
