// Private BASM real-time revision. Six-operator Musical Range lineage preserved.
#include "braids/basimilus_engine.h"
#include "braids/resources.h"
#include <algorithm>
#include <cstdlib>
#ifndef BASM_ARITH_SINE
#define BASM_ARITH_SINE 3
#endif
#ifndef BASM_MIN_DECAY_MS
#define BASM_MIN_DECAY_MS 275
#endif
namespace plaits { namespace {
const int32_t kOne=0x1000000;
enum { kDirty=0,kTrigger=1,kPitch=3,kTimbre=4,kColor=5,kMetal=6,
 kNoiseWeight=8,kPitchDepth=11,kPitchRate=12,kPitchEnv=13,
 kNoiseHold=14,kNoiseCount=15,kNoiseSeed=16,kNoiseValue=17,
 kAntiFade=18,kLastOutput=19,kAntiOrigin=20,kNorm=21,kBodyMs=22,kPitchOffset=23,
 kNoiseEnv=29,kNoiseRate=30,kRatio=50,kRate48=56,kBaseInc=62,kMaxInc=63,
 kPhase=71,kWeightSum=77,kPitchRate48=78,kRatesValid=79,
 kGate=90,kOldGate=91,kSustainTarget=92,kReleasing=93,kEnvelopeBias=94,kNoiseBias=100,
 kPeriodRate=105,kFmRatio=111,kSubtick=117,kWaveSegment=118,kWaveMorph=119,
 kTonalShift=120,kPrevious=121,kNext=122,kWet=123,kOldT=124,kOldC=125,kDrive=126 };
inline int32_t Mul24(int32_t a,int32_t b){return static_cast<int32_t>((static_cast<int64_t>(a)*b)>>24);}
inline int32_t Clip(int32_t x){return std::max<int32_t>(0,std::min<int32_t>(32767,x));}
inline int32_t Sine(uint32_t p,bool reconstructed=false){
#if BASM_ARITH_SINE == 3
 if(reconstructed){
  const int32_t q=(p&0x7fffffu)>>9;
  const int32_t y=std::min<int32_t>(16384,(q<<2)-((q*q)>>12));
  return p&0x800000u?y:-y;
 }
#endif
#if BASM_ARITH_SINE == 1
 const int32_t q=(p&0x7fffffu)>>9;
 const int32_t y=std::min<int32_t>(16384,(q<<2)-((q*q)>>12));
 return p&0x800000u?y:-y;
#elif BASM_ARITH_SINE == 2 || BASM_ARITH_SINE == 3
 const int32_t u=(p&0x7fffffu)>>8;
 int32_t y=(u*(32768-u))>>14;
 y-=((((y*(16384-y))>>14)*7373)>>15);
 y=(y*255)>>8;
 return p&0x800000u?y:-y;
#else
 p=(p+0xc00000u)&0xffffffu;const uint32_t i=p>>16;
 const int32_t a=braids::wav_sine[i],b=braids::wav_sine[i+1];
 return (a+(((b-a)*static_cast<int32_t>(p&65535u))>>16)-127)>>1;
#endif
}
inline int32_t Osc(int segment,uint32_t p,int32_t morph){
 p&=0xffffffu;int32_t a,b;
 if(segment==0){a=((0x800000u-p)&0xffffffu)>>9;b=p>0x800000u?32767:0;}
 else if(segment==1){a=p>0x800000u?32767:0;b=16384+Sine(p,true);}
 else {
  int32_t u=(p+0x400000u)&0xffffffu;if(u>0x800000)u=kOne-u;
  const int32_t triangle=(0x800000-u)>>8;
  if(segment==2){a=16384+Sine(p);b=triangle;}
  else {a=triangle;b=((0x800000u-p)&0xffffffu)>>9;}
 }
 return a+(((b-a)*morph)>>15)-16384;
}
uint32_t Increment(int16_t pitch){
 int32_t ref=static_cast<int32_t>(pitch)-16384;
 unsigned shifts=0;while(ref<0){ref+=1536;++shifts;}
 const uint32_t a=braids::lut_oscillator_increments[ref>>4];
 const uint32_t b=braids::lut_oscillator_increments[(ref>>4)+1];
 return (a+((static_cast<int32_t>(b-a)*(ref&15))>>4))>>shifts>>7;
}
// Q16 envelope and pole. Product plus ceil bias fits unsigned 32 bits.
inline uint32_t Decay(uint32_t a,uint32_t rate){return a-((a*rate+65535u)>>16);}

}
void BasimilusEngine::Init(void*){Reset();}
void BasimilusEngine::Reset(){
 std::fill(e_,e_+128,0);
 for(int k=0;k<6;++k)op_[k]=Operator();
 samples_since_trigger_=4800;
 remainder_ticks_=current_out_=dc_x_q25_=dc_y_q25_=0;
 last_=next_=0;first_=true;block_pending_=false;half_=0;
}
void BasimilusEngine::Parametros(){
 const uint32_t dirty=e_[kDirty];const bool trigger=e_[kTrigger]!=0;
 if(!(dirty||trigger))return;
 const bool tc=dirty&6, t_changed=dirty&2,c_changed=dirty&4;
 const int32_t t=e_[kTimbre],c=e_[kColor];
 if(trigger||e_[kGate])e_[kReleasing]=0;
 else if((dirty&8)&&e_[kSustainTarget])e_[kReleasing]=1;
 if(c_changed||(dirty&8)){
  // 0..65% remains percussive. Smoothstep floor from 65% to full sustain.
  const int32_t u=Clip(((c-21299)*32767)/11468);
  const int32_t u2=(u*u)>>15;
  const int32_t mix=c==32767?32767:(u2*(98301-2*u))>>15;
  e_[kSustainTarget]=e_[kGate]?(mix==32767?65535:mix*2):0;
 }
 if(t_changed){
  const int32_t metal=Clip((t-24576)*4),richness=Clip(t*2-8192);
  const int32_t spread=Clip((t-16384)*2);e_[kMetal]=metal;
  static const uint8_t detune[6]={0,1,2,3,6,7};
  int32_t sum=0;
  for(int k=0;k<6;++k){
   const int32_t weight=k==0?32767-metal:(richness*(32767-(k-1)*4096))>>15;
   op_[k].weight=weight;sum+=weight;
   const int32_t additive=(k+1)*4096;
   const int32_t metallic=(k+1)*2048+((spread*detune[k])>>4);
   op_[k].ratio=additive+(((metallic-additive)*metal)>>15);
  }
  e_[kWeightSum]=sum;
  int32_t w;
  if(t<8192)w=0x800000;
  else if(t<16384)w=0x800000+(t-8192)*512;
  else if(t<24576)w=0xc00000+(((t-16384)*2867)>>2);
  else w=0x1199800+(t-24576)*768;
  e_[kWaveSegment]=(static_cast<uint32_t>(w)>>22)&3;
  e_[kWaveMorph]=(static_cast<uint32_t>(w)&0x3fffffu)>>7;
 }
 if(c_changed){
  const int32_t c2=(c*c)>>15;
  e_[kBodyMs]=BASM_MIN_DECAY_MS+(((1800-BASM_MIN_DECAY_MS)*c2)>>15);
  e_[kPitchRate48]=std::max<int32_t>(1,(683*4096)/(4096+c));
  e_[kNoiseRate]=std::max<int32_t>(1,(4716*256)/(1536+c));
  e_[kDrive]=4096+((7*c2)>>3);
 }
 if(tc){
  const int32_t liquid=Clip(32767-std::abs(t-20480)*8),kick=Clip((8192-t)*4);
  e_[kPitchDepth]=(((kick*(32767-c))>>15)>>8)+((liquid*(1024+(c>>4)))>>15);
  e_[kNoiseWeight]=(Clip((t-20480)*8)*(8192+(3*c)/4))>>15;
  e_[kNorm]=static_cast<int32_t>((50000u<<15)/std::max<int32_t>(32768,e_[kWeightSum]+e_[kNoiseWeight]));
  e_[kWet]=(Clip(((c-8192)*4)/3)*(16384+(t>>1)))>>15;
  const uint32_t rate=2414430u/static_cast<uint32_t>(e_[kBodyMs]);
  for(int k=0;k<6;++k){
   const uint32_t factor=32768u+k*(4096u+((32767-t)>>2));
   op_[k].rate48=(rate*factor)>>15;
  }
 }
 // A Q7 pitch change only updates six increments, noise clock and cadence.
 if(dirty&3){
  const uint32_t inc=Increment(static_cast<int16_t>(e_[kPitch]));e_[kBaseInc]=inc;
  uint32_t maximum=0;
  for(int k=0;k<6;++k){
   const uint32_t v=e_[kMetal]?static_cast<uint32_t>((static_cast<uint64_t>(inc)*op_[k].ratio+2048)>>12):inc*(k+1);
   op_[k].increment=v;maximum=std::max(maximum,v);
  }
  e_[kMaxInc]=maximum;
  for(int k=0;k<5;++k)op_[k].fm_ratio=op_[k+1].increment>>8;
  e_[kNoiseHold]=std::max<int32_t>(1,16>>std::min<int32_t>(8,e_[kPitch]/1536));
 }
 // Spectral policy: allow 12 kHz for smooth low partials, 24 kHz for the
 // high-partial / Metal bank. Continuous threshold plus 10% hysteresis.
 const int32_t brightness=Clip((t-8192)*4);
 const uint32_t limit=1048576u-((static_cast<uint32_t>(brightness)*87381u)>>12);
 const uint32_t band=e_[kMaxInc];const int old_shift=e_[kTonalShift];
 const int shift=old_shift==2?(band>limit+limit/10?1:2):
     old_shift==1?(band<limit-limit/10?2:1):(band<=limit?2:1);
 e_[kTonalShift]=shift;
 if(tc||(dirty&8)||trigger||old_shift!=shift){
  e_[kPitchRate]=e_[kPitchRate48]<<shift;
  for(int k=0;k<6;++k){
   const uint32_t factor=32768u+k*(4096u+((32767-t)>>2));
   // Release T60 250 ms after leaving a held gate in the sustain region.
   const int32_t r=e_[kReleasing]?(9657u*factor)>>15:op_[k].rate48;
   const int32_t r2=2*r-Mul24(r,r);
   const int32_t rate=shift==2?2*r2-Mul24(r2,r2):r2;
   uint32_t q=std::max<int32_t>(1,std::min<int32_t>(65535,(rate+128)>>8));
   const uint32_t target=e_[kSustainTarget];
   // Blend the one-shot pole towards Iteritas' 5 ms amplitude settling pole.
   // Cache the source term: held envelopes cost only one extra load/add.
   const int32_t rise=shift==2?1088:545;
   q+=((rise-static_cast<int32_t>(q))*static_cast<int32_t>(target))>>16;
   op_[k].rate=q;
   e_[kEnvelopeBias+k]=(target*q+65535u)>>16;
  }
 }
 if(c_changed||(dirty&8))
  e_[kNoiseBias]=((e_[kSustainTarget]>>1)*e_[kNoiseRate]+32767)>>15;
 if(e_[kSubtick]>=(1<<shift))e_[kSubtick]&=(1<<shift)-1;
 if(trigger){
  e_[kAntiOrigin]=e_[kLastOutput];e_[kAntiFade]=32767;
  e_[kPitchEnv]=32767;e_[kPitchOffset]=0;e_[kNoiseEnv]=32767;
  e_[kNoiseSeed]=5;e_[kNoiseCount]=0;e_[kSubtick]=0;e_[kPrevious]=e_[kNext]=0;
  for(int k=0;k<6;++k){op_[k].envelope=65535;op_[k].phase=0;}
 }
 e_[kDirty]=e_[kTrigger]=0;
}
void BasimilusEngine::PrepareNative(){
 Parametros();op_[5].fm_ratio=op_[0].phase>>8;block_pending_=false;
}
__attribute__((always_inline)) inline int32_t BasimilusEngine::Muestra(){
 e_[kNoiseEnv]-=(e_[kNoiseEnv]*e_[kNoiseRate]+32767)>>15;
 e_[kNoiseEnv]+=e_[kNoiseBias];
 int32_t noise=0;
 if(e_[kNoiseWeight] && e_[kNoiseEnv]){
  if(e_[kNoiseCount]<=0){
   const uint32_t sd=e_[kNoiseSeed],hh=16807u*(sd>>16);
   const uint32_t ns=((hh<<16)&0x7fff0000u)+(hh>>15)+16807u*(sd&65535u);
   e_[kNoiseSeed]=ns;e_[kNoiseValue]=(static_cast<int32_t>(ns&0xffffffu)-0x800000)>>9;e_[kNoiseCount]=e_[kNoiseHold];
  }
  --e_[kNoiseCount];noise=(e_[kNoiseValue]*((e_[kNoiseEnv]*e_[kNoiseWeight])>>15))>>15;
 }
 const int shift=e_[kTonalShift];int32_t tonal;
 const int32_t* envelope_bias=e_+kEnvelopeBias;
 if(!e_[kSubtick]){
  e_[kPrevious]=e_[kNext];
  const int32_t pitch_delta=(e_[kPitchEnv]*e_[kPitchRate]+32767)>>15;
  e_[kPitchEnv]-=pitch_delta;
  e_[kPitchOffset]=(static_cast<uint32_t>(e_[kPitchOffset])+static_cast<uint32_t>(pitch_delta*e_[kPitchDepth]))&0xffffffu;
  const uint32_t offset=e_[kPitchOffset];int32_t sum=0;
  const int segment=e_[kWaveSegment],morph=e_[kWaveMorph];
  if(!e_[kMetal]){
   for(Operator* op=op_;op!=op_+6;++op){
    const uint32_t amp=Decay(op->envelope,op->rate)+*envelope_bias++;op->envelope=amp;
    const uint32_t phase=op->phase;
    if(op->weight && amp>=2u){const int32_t v=(Osc(segment,phase+offset,morph)*static_cast<int32_t>(amp>>1))>>15;sum+=(v*op->weight)>>15;}
    op->phase=(phase+(op->increment<<shift))&0xffffffu;
   }
  }else{
   const int32_t metal=e_[kMetal];int32_t mod=(noise*metal)>>15;
   for(Operator* op=op_;op!=op_+6;++op){
    const uint32_t amp=Decay(op->envelope,op->rate)+*envelope_bias++;op->envelope=amp;
    const uint32_t phase=op->phase;
    const int32_t v=amp>=2u?(Osc(segment,phase+offset,morph)*static_cast<int32_t>(amp>>1))>>15:0;
    sum+=(v*op->weight)>>15;
    const int32_t fm=static_cast<int32_t>(static_cast<uint32_t>(mod)*static_cast<uint32_t>(op->fm_ratio))>>7;
    const uint32_t step=op->increment+static_cast<uint32_t>(fm);
    op->phase=(phase+(step<<shift))&0xffffffu;mod=(v*metal)>>15;
   }
  }
  e_[kNext]=sum;tonal=e_[kPrevious];
 }else tonal=e_[kPrevious]+((e_[kNext]-e_[kPrevious])*e_[kSubtick]>>shift);
 e_[kSubtick]=(e_[kSubtick]+1)&((1<<shift)-1);
 int32_t y=((tonal+noise)*e_[kNorm])>>15;
 if(e_[kWet]){
 const int32_t driven=(y*e_[kDrive])>>12;
 const uint32_t wrapped=(static_cast<uint32_t>(driven)+32768u)&131071u;
 const int32_t folded=static_cast<int32_t>(wrapped<=65536u?wrapped:131072u-wrapped)-32768;
 y+=((folded-y)*e_[kWet])>>15;
 }
 y=(y*24576)>>15;
 if(e_[kAntiFade]){y+=((e_[kAntiOrigin]-y)*e_[kAntiFade])>>15;e_[kAntiFade]=std::max<int32_t>(0,e_[kAntiFade]-683);}
 e_[kLastOutput]=y;return y*512;
}
// The existing 96k adapter and 8ms macro slew follow unchanged.
void BasimilusEngine::RenderFixed(int16_t pitch, uint16_t timbre,
    uint16_t color, bool trigger, int16_t* out, size_t size) {
  if (timbre > 32767) timbre = 32767;
  if (color > 32767) color = 32767;
  // Keep subaudible ADC jitter from rebuilding all rates each block.
  uint16_t old_t = static_cast<uint16_t>(e_[kOldT]);
  uint16_t old_c = static_cast<uint16_t>(e_[kOldC]);
  if (!first_ && !trigger) {
    const int32_t dt = static_cast<int32_t>(timbre) - old_t;
    const int32_t dc = static_cast<int32_t>(color) - old_c;
    // Full-range, bounded control slew (~8 ms for a full throw). No dead
    // regions or restricted maximum; triggers use their requested controls.
    if (dt >= -8 && dt <= 8) timbre = old_t;
    else if (dt > 1024) timbre = old_t + 1024;
    else if (dt < -1024) timbre = old_t - 1024;
    if (dc >= -8 && dc <= 8) color = old_c;
    else if (dc > 1024) color = old_c + 1024;
    else if (dc < -1024) color = old_c - 1024;
  }
  pitch=std::max<int16_t>(0,std::min<int16_t>(16383,pitch));
  const uint32_t dirty=(first_||pitch!=e_[kPitch]?1:0)|(first_||timbre!=old_t?2:0)|(first_||color!=old_c?4:0)|(e_[kGate]!=e_[kOldGate]?8:0);
  e_[kOldGate]=e_[kGate];
  e_[kPitch]=std::max<int32_t>(0,std::min<int32_t>(16383,static_cast<int>(pitch)));
  e_[kTimbre]=timbre;e_[kColor]=color;
  e_[kOldT]=timbre;e_[kOldC]=color;e_[kDirty]=dirty;
  const uint32_t elapsed = samples_since_trigger_ + size;
  samples_since_trigger_ = elapsed < 4800 ? elapsed : 4800;
  if (trigger || first_) {
    e_[2] = samples_since_trigger_ < 4800 ? 1 : 0;
    e_[kTrigger] = 1;
    samples_since_trigger_ = 0;
  }
  first_ = false;
  block_pending_ = true;
  // One inlined native path, with interpolation state preserved for odd sizes.
  if(size>static_cast<size_t>(half_) && block_pending_)PrepareNative();
  int16_t previous=last_,next=next_;uint8_t half=half_;
  for(size_t i=0;i<size;++i){
    if(!half){previous=next;next=Next48();out[i]=previous;half=1;}
    else {out[i]=(static_cast<int32_t>(previous)+next)/2;half=0;}
  }
  last_=previous;next_=next;half_=half;

}
__attribute__((always_inline)) inline int16_t BasimilusEngine::Next48() {
  // Fixed 48 kHz native processing. The former variable-time integration
  // loop is gone; the oscillator increments, noise clock and envelopes were
  // converted in PrepareNative(). Keep noise/transients/folding at 48 kHz.
  // Preserve the installed adapter's 1/2 gain (its integration constant
  // is 1/10000 for a 5000-tick output period); do not double the output.
  const int32_t x = Muestra() >> 9;
  const int32_t x_q25 = x * 1024;
  // BASM-only 5 Hz DC blocker; Q31, preserve the 35..100 Hz body.
  // 5 Hz leak, factored Q20 product bounded in signed 32 bits. Pole differs
  // from the reference by <0.01%, avoiding a 64-bit product per native sample.
  const int32_t leak=(((dc_y_q25_>>10)*686)+512)>>10;
  const int32_t y_q25=dc_y_q25_-leak+x_q25-dc_x_q25_;
  dc_x_q25_ = x_q25; dc_y_q25_ = y_q25;
  const int32_t y = (y_q25 + 512) >> 10;
  return static_cast<int16_t>(y > 32767 ? 32767 : y < -32768 ? -32768 : y);
}
}  // namespace plaits
