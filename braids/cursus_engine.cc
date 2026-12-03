// Private derivative of the handoff Cursus reconstruction. No redistribution grant.
// Generators: original FWHT/IFFT/D4 equations; scheduler, controls, fixed-rate
// reader and bounded integer reciprocal are BRAIDFORGE adaptations.
#include "braids/cursus_engine.h"
#include <string.h>
namespace braids {
volatile uint8_t cursus_mode = 0;
namespace {
const int32_t O=0x1000000;
#include "braids/cursus_tablas.h"
inline __attribute__((always_inline)) int32_t Mul(int32_t a,int32_t b){return int32_t((int64_t(a)*b)>>24);}
inline __attribute__((always_inline)) int32_t Add(int32_t a,int32_t b){return int32_t(uint32_t(a)+uint32_t(b));}
inline __attribute__((always_inline)) int32_t Sub(int32_t a,int32_t b){return int32_t(uint32_t(a)-uint32_t(b));}
inline __attribute__((always_inline)) int32_t Abs(int32_t a){return a<0?int32_t(0u-uint32_t(a)):a;}
inline __attribute__((always_inline)) int32_t Clamp(int32_t a){return a>O?O:(a < -O?-O:a);}
inline __attribute__((always_inline)) int32_t Para(int32_t d){int32_t x=((d>>2)+0x1400000)&0x7fffff;int32_t y=(x-2*Mul(x,x))*8;return y>=O?O:y;}
// <= 31 ppm seed error; bounded one UDIV, no float or 64-bit division.
// Clamping at 2^18 also prevents legacy negative normalization overflow.
__attribute__((noinline)) int32_t Inv(int32_t a){
 if(a<0x40000)a=0x40000;
 unsigned s=__builtin_clz(uint32_t(a));uint32_t n=uint32_t(a)<<s;
 return (0xffffffffu/(n>>16))<<s;
}
int32_t Exp(int i){if(i>=4096)return 2*O;
 uint64_t a=kExpA[i>>6],b=kExpB[i&63];
 uint32_t ah=a>>32,al=a,bh=b>>32,bl=b;
 return int32_t((a+uint64_t(ah)*bh+((uint64_t(ah)*bl)>>32)+((uint64_t(al)*bh)>>32))>>38);
}
inline __attribute__((always_inline)) int32_t Soft(int32_t x){x=Clamp(x);int32_t a=Abs(x),y=2*a-Mul(a,a);return x<0?-y:y;}
int32_t Q31(int32_t a,int32_t b,int32_t c,int32_t d){
 uint64_t z=uint64_t(int64_t(a)*b)+uint64_t(int64_t(c)*d)+0x80000000ull;
 return int32_t(uint32_t(z>>32));
}
}
void CursusEngine::Init(){memset(this,0,sizeof(*this));done_t_=done_c_=-100000;ti_=co_=-1;threshold_=active_threshold_=O;inverse_=active_inverse_=O;}
void CursusEngine::SetMode(unsigned m){if(m>=CURSUS_MODES)m=0;if(m==mode_)return;Init();mode_=m;}
void CursusEngine::Controls(int16_t t,int16_t c){
 if(t<0)t=0;if(c<0)c=0;
 if(ti_<0){ti_=t;co_=c;}else{ti_+=(int(t)-ti_+4)>>3;co_+=(int(c)-co_+4)>>3;}
 // Macros Q24: center .05..1, width .85.. .35, structure .35.. .65.
 int32_t T=ti_>=32764?O:ti_<<9,C=co_>=32764?O:co_<<9;
 int32_t raw=0xccccd+Mul(T,0xf33333),c5=raw*5;
 int32_t e=int32_t(uint32_t(Exp((c5>>12)&4095))<<(c5>>24))>>5;
 center_=e;width_=0xd99999-(T>>1);structure_=0x599999+Mul(T,0x4ccccd);
 int32_t fo=C>=0xc00000?O:Mul(C,0x1555555);
 fold_=2*fo-Mul(fo,fo);
 int32_t ed=C<=0x8ccccd?0:Mul(C-0x8ccccd,0x238e38e);if(ed>O)ed=O;
 ed=Mul(Mul(ed,ed),3*O-2*ed);edge_=co_>=32764?0:O-ed;
 int32_t f=fold_;if(mode_==2){f=Mul(f,0x1555555);if(f>O)f=O;}
 int32_t l=0x199999+Mul(O-f,0xe66666);
 if(l!=threshold_){threshold_=l;inverse_=Inv(l);}
}
void CursusEngine::StartJob(){
 job_t_=ti_;job_c_=co_;jc_=center_;jw_=width_;js_=structure_;
 memset(work_,0,sizeof(work_));memset(scratch_,0,sizeof(scratch_));
 job_index_=0;stage_=1;length_=1;minimum_=maximum_=0;
 if(mode_==0){int32_t r=Mul(Abs(js_-0x800000)*2,0x600000)+0x200000;ja_=Mul(O-r,jw_)+r;}
#if CURSUS_MODES >= 2
 if(mode_==1){int32_t sw=2*Abs(js_-0x800000)-0xc00000;sw=sw<0?0:sw*2;int32_t r=sw<jw_?jw_:sw;if(r>O)r=O;
 ja_=Mul(O-r,0x14ccccc);jb_=Mul(jc_,0xe66666);
 }
#endif
#if CURSUS_MODES >= 3
 if(mode_==2){
  int32_t w=Mul(jw_,0xc00000)+0x400000;
  for(int k=1;k<=5;++k){int32_t pos=O-jc_-int32_t((uint32_t(k)*O)/5);jy_[k]=Para(Clamp(Mul((O-w)*5,pos)));}
 }
#endif
}
// Four bounded work units per block; no complete regeneration on a CV change.
void CursusEngine::Job(){
 if(!stage_){if(Abs(ti_-done_t_)<49)return;StartJob();}
 for(int quota=0;quota<4 && stage_;++quota){
  int j=job_index_;
  if(stage_==1){
   if(mode_==0){
    int i=j+1;int32_t d=i*0x80000+(O-(jc_>>1))-O;
    int32_t w=Clamp(Mul((O-ja_)*32,d));int32_t pa=(i&1)?O-js_:js_;if(i==1)pa=O;
    int32_t v=Mul(Para(w),pa);int row=kWalshFila[j];
    work_[row]=Add(work_[row],((kWalshSigno>>i)&1)?-v:v);
    if(++job_index_==31){stage_=2;job_index_=0;length_=1;}
   }
#if CURSUS_MODES >= 2
   else if(mode_==1){
    int h=j+1;int32_t u=Mul(ja_,int32_t(uint32_t(j)*0xf0f0f0u)-16*jb_);
    int32_t g=Abs(u)<O?O-Mul(u,u):0;if(h!=1)g=Mul(g,(h&1)?js_:O-js_);
    int p=(7*j)&15,vr=Mul(kSin16[p],g),vi=Mul(kCos16[p],g);
    work_[h]=work_[32-h]=vr;scratch_[h]=vi;scratch_[32-h]=-vi;
    if(++job_index_==16){stage_=5;job_index_=0;}
   }
#endif
#if CURSUS_MODES >= 3
   else{
    int n=1;while(n*2<=j)n*=2;
    int32_t v;if(j==0)v=0;else if(j==1)v=jy_[5];else{int k=5-__builtin_ctz(unsigned(n));int z=j-n;v=z==n/2?jy_[k]:Mul(Para(Clamp((z-n/2)*(O-js_))),jy_[k]);}
    work_[j]=v;
    if(++job_index_==32){stage_=6;job_index_=0;length_=2;}
   }
#endif
  }else if(stage_==2){ // Walsh radix-2, 16 butterflies/stage.
   int len=length_,a=(j/len)*(len*2)+j%len,b=a+len;int32_t x=work_[a],y=work_[b];work_[a]=Add(x,y);work_[b]=Sub(x,y);
   if(++job_index_==16){job_index_=0;length_*=2;if(length_==32)stage_=3;}
  }
#if CURSUS_MODES >= 2
  else if(stage_==5){ // Fourier bit reversal.
   int v=((j&1)<<4)|((j&2)<<2)|(j&4)|((j&8)>>2)|((j&16)>>4);
   if(v>j){int32_t a=work_[j];work_[j]=work_[v];work_[v]=a;a=scratch_[j];scratch_[j]=scratch_[v];scratch_[v]=a;}
   if(++job_index_==32){stage_=7;job_index_=0;length_=2;}
  }else if(stage_==7){
   int m=length_,half=m/2,a=(j/half)*m+j%half,b=a+half,p=(j%half)*(32/m);
   int32_t wr,wi;if(p<8){wr=kSinQ[8-p];wi=kSinQ[p];}else{wr=-kSinQ[p-8];wi=kSinQ[16-p];}
   int32_t tr=Q31(work_[b],wr,scratch_[b],-wi)*2,im=Q31(work_[b],wi,scratch_[b],wr)*2,x=work_[a],y=scratch_[a];
   work_[a]=Add(x,tr);work_[b]=Sub(x,tr);scratch_[a]=Add(y,im);scratch_[b]=Sub(y,im);
   if(++job_index_==16){job_index_=0;length_*=2;if(length_==64)stage_=3;}
  }
#endif
#if CURSUS_MODES >= 3
  else if(stage_==6){
   int n=length_,ia=(j+n-1)&(n-1);int32_t a=work_[j],d=work_[n+j],am=work_[ia],dm=work_[n+ia];
   scratch_[2*j]=Mul(a,kH0)+Mul(d,kH3)+Mul(am,kH2)+Mul(dm,kH1);
   scratch_[2*j+1]=Mul(a,kH1)+Mul(d,-kH2)+Mul(am,kH3)+Mul(dm,-kH0);
   if(++job_index_==n){stage_=8;job_index_=0;}
  }else if(stage_==8){
   work_[j]=scratch_[j];if(++job_index_==2*length_){job_index_=0;length_*=2;stage_=length_==32?3:6;}
  }
#endif
  else if(stage_==3){
   int32_t v=work_[j];if(v<minimum_)minimum_=v;if(v>maximum_)maximum_=v;
   if(j && Abs(Sub(v,work_[j-1]))>int32_t(jump_)){/* jump determined below using full precision */}
   if(++job_index_==32){
    int32_t span=Sub(maximum_,minimum_);if(mode_==0 && span<=0x20000){done_t_=job_t_;stage_=0;break;}if(mode_==1){int32_t peak=maximum_>-minimum_?maximum_:-minimum_;scale_=peak<0x20000?O:Inv(peak);}
    else scale_=mode_==0?2*Inv(span):Mul(Inv(Add(span,0x40000)),0xe66666);
    stage_=4;job_index_=0;
   }
  }else if(stage_==4){
   int32_t v=work_[j];int32_t normalized=mode_==1?Mul(v,scale_):mode_==0?Mul(Sub(v,minimum_),scale_)-O:Mul(Sub(Sub(v,minimum_),(maximum_-minimum_)/2),scale_);
   // Publish uses work_ as second buffer: never expose a partial target.
   scratch_[j]=normalized;
   if(++job_index_==32){
    memcpy(target_,scratch_,sizeof(target_));
    int32_t best=0;start_=0;for(int k=1;k<32;++k){int32_t d=Abs(Sub(target_[k],target_[k-1]));if(d>best){best=d;start_=k-1;}}
    done_t_=job_t_;done_c_=job_c_;stage_=0;
   }
  }
 }
}
// Algebraically factored shared cubic B-spline / point blend. Rounding differs
// from the reconstructed nested expression; all modes use this one reader.
__attribute__((optimize("O2"))) int32_t CursusEngine::Read(uint32_t ph) const{
 int i=ph>>27;int32_t u=(ph>>3)&0xffffff;
 int32_t a=table_[i],b=table_[(i+1)&31],c=table_[(i+2)&31],d=table_[(i+3)&31];
 if(!edge_)return c>>2;
 int32_t p3=Mul(-a+3*b-3*c+d,edge_),p2=Mul(3*a-6*b+3*c,edge_),p1=Mul(-3*a+3*c,edge_);
 int32_t s=Mul(Mul(Mul(p3,u)+p2,u)+p1,u)+Mul(a+4*b,edge_)+c;
 return Mul(s,0x800000-Mul(edge_,0x2aaaab))>>1;
}
__attribute__((optimize("O2"))) int32_t CursusEngine::Sample(){
 int32_t e=edge_;
 int32_t pp=(phase_>>27)*0x80000+Mul(int32_t((phase_>>3)&0xffffff)>>5,e);
 int32_t r=Read(phase_);int32_t gain=mode_==1?0x1400000-(e>>1):0x2800000-e;
 r=Mul(r,gain);int32_t y;
 if(mode_==0){int32_t tri=pp>0x800000?O-pp:pp;int32_t gw=Mul(fold_,tri)+0x800000;y=Soft(Mul(r>>1,gw*2));}
 else{int32_t g=fold_>0xc00000?(fold_-0xc00000)*4:0;y=Soft(Mul(Mul(g,pp)+O,Mul(r,0x1400000)));}
 if(y && ((y>0 && previous_y_<=0)||(y<0 && previous_y_>=0))){active_threshold_=threshold_;active_inverse_=inverse_;}
 previous_y_=y;
 // |Soft(y)| <= 1, L >= .1: at most five reflections, never an unbounded loop.
 for(int n=0;n<5 && Abs(y)>active_threshold_;++n)y=y>0?2*active_threshold_-y:-y-2*active_threshold_;
 int32_t v=Mul(y,active_inverse_);
 if(mode_==0)v=Soft(2*Mul(v,O-Mul(fold_,0xc00000)));
 else if(mode_==1)v=Soft(v+Mul(v,O-fold_));
 else{int32_t z=v-dcx_+Mul(dcy_,0xff8000);dcx_=v;dcy_=z;v=Soft(z);}
 phase_+=increment_;
 return polarity_?-v:v;
}
__attribute__((optimize("O2"))) void CursusEngine::RenderFixed(uint32_t inc,int16_t t,int16_t c,bool trigger,const uint8_t* sync,int16_t* out,size_t size){
 SetMode(cursus_mode);Controls(t,c);increment_=inc<<1;Job();
 // 32 coefficients / block: equivalent ~10.7ms smoothing at 4k blocks/sec.
 for(int j=0;j<32;++j)table_[j]+=((target_[j]-table_[j])*3)>>7;
 if(trigger)pending_sync_=1;
 for(size_t i=0;i<size;++i){
  if(sync && sync[i])pending_sync_=1;
  if(!parity_){
   if(pending_sync_){phase_=uint32_t(start_)<<27;polarity_^=1;pending_sync_=0;}
   previous_output_=next_output_;next_output_=Sample();
  }
  int32_t v=parity_?next_output_:(previous_output_+next_output_)/2;
  int32_t p=v>>9;if(p>32767)p=32767;if(p<-32768)p=-32768;out[i]=p;parity_^=1;
 }
}
}
