/* The engine of HAZE, as used by SAKURA for its Haze Dusk and Haze Clear programs. It is a file of its own so that the two sets of names stay apart.
   HAZE: two reverbs by Emilie Gillet, reworked to run in blocks at any sample rate.
   DUSK follows clouds/dsp/fx/reverb.h (32 kHz, 12-bit delay memory), CLEAR follows beads/dsp/fx/reverb.h (48 kHz, 16-bit),
   from github.com/pichenettes/eurorack.

   Copyright 2014 Emilie Gillet (emilie.o.gillet@gmail.com)

   Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
   documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
   rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
   permit persons to whom the Software is furnished to do so, subject to the following conditions:
   The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
   Software.
   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
   WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
   COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
   OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

   Both are the Griesinger topology from Dattorro's paper: 4 allpass diffusers on the input, then a loop of two halves,
   each 2 allpasses and a long delay, with slow modulation. Changes from the originals: delay times and filters follow
   the sample rate, the LFOs glide instead of stepping, and decay, tone, low cut, drift and mix are on knobs. */
#include <math.h>
/* the unit's glibc is 2.13: ask for the original versions of the maths functions that were updated later */
#if defined(__arm__)&&defined(__linux__)
__asm__(".symver exp,exp@GLIBC_2.4\n.symver pow,pow@GLIBC_2.4\n.symver exp2,exp2@GLIBC_2.4\n");
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define NP 6
enum {DECAY,TONE,LOWCUT,DRIFT,MODE,MIX};
typedef struct { const char *name; double min,max,def; int kind; } qp_t; /* kind 0 knob, 1 knob with a centre, 2 switch */
static const qp_t P[NP]={{"Decay",0,1,0.4,0},{"Tone",0,1,0.5,1},{"Low Cut",0,1,0.2,0},{"Drift",0,1,0.5,1},{"Mode",0,1,0,2},{"Mix",0,1,0.35,0}};
#define BN 64
typedef struct { double sr; int len[10]; float unit,kap,smear_c,smear_a,smear_w,d2c,d2a,d1a; double loop,tone; } md_t;
/* order: ap1-4, dap1a, dap1b, del1, dap2a, dap2b, del2 */
static const md_t MD[2]={
  {32000,{113,162,241,399,1653,2038,3411,1913,1663,4782},4096.f,0.7f,40,30,100,4730,50,0,15460/32000.0,4667},
  {48000,{150,214,319,527,2182,2690,4501,2525,2197,6312},32768.f,0.625f,50,40,100,6286,25,20,20407/48000.0,7000}};
typedef struct { int16_t *b; int n,w,d; } dl_t; /* ring of n samples, writes at w, reads d back */
typedef struct { double v[NP]; double sr,size,rate; int mode; int16_t *mem; size_t bytes; dl_t l[10]; float unit,kap,sc,sa,sw,d2c,d2a,d1c,d1a;
  float krt,krt_t,klp,klp_t,khp,hp[2],lp[2],dry,wet,send,dry_t,wet_t,send_t,drift,drift_t,fade; double ph[2]; float lfo[2]; int quiet,rest; float meter[2]; } fx_t;
static double decay_sec(double v){return pow(60.0,v);}                     /* 1 to 60 s */
/* what you hear: rounding in the delay memory eats into long tails, far more so with 12 bits (fitted to measurements) */
__attribute__((unused)) static double heard_sec(int m,double v){return 1/(1/decay_sec(v)+(m?1/60.0:1/13.5));}
static double tone_hz(int m,double v){double f=MD[m].tone*pow(2,v<0.5?6.6*(v-0.5):3.8*(v-0.5)); return f>18000?18000:f;}
static double cut_hz(double v){return v<=0?0:20*pow(50.0,v);}              /* off, 20 Hz to 1 kHz */
static float loop_gain(int m,double v,double size){double k=pow(10,-1.5*MD[m].loop*size/decay_sec(v)); return (float)(k>0.985?0.985:k);}
static void fx_calc(fx_t *f){
  int m=f->mode; double mx=f->v[MIX]; f->krt_t=loop_gain(m,f->v[DECAY],f->size);
  double fc=tone_hz(m,f->v[TONE]); if(fc>f->sr*0.45)fc=f->sr*0.45; f->klp_t=(float)(1-exp(-2*M_PI*fc/f->sr));
  f->khp=(float)(1-exp(-2*M_PI*cut_hz(f->v[LOWCUT])/f->sr)); f->drift_t=(float)(2*f->v[DRIFT]);
  /* turning Mix down sends less in and leaves the tail to ring out, as the later module does */
  double q=mx*(2-mx),in=0.2*(1-0.333*f->krt_t); f->dry_t=(float)((1-mx)*(1+mx)); f->send_t=(float)(q*(2-q)*in*pow(10,-0.175*f->v[DECAY])); f->wet_t=(float)((m?0.42:0.27)/in);
}
static void fx_set(fx_t *f,int id,double v){ if(id<0||id>=NP)return; if(!(v>0))v=0; if(v>1)v=1; if(P[id].kind==2)v=v>=0.5; if(f->v[id]!=v){f->v[id]=v; if(id!=MODE)fx_calc(f);} }
static int ln(int m,int i,double sr){return (int)((MD[m].len[i]-1)*sr/MD[m].sr+0.5);}
static size_t need(int m,double sr){size_t n=0; for(int i=0;i<10;i++)n+=(size_t)(ln(m,i,sr)+((i==9||i==6)?(int)(120*sr/32000):0)+BN+8); return n;}
static void fx_mode(fx_t *f,int m){ /* lays the ten delays out in memory and empties them */
  const md_t *d=&MD[m]; double s=f->sr/d->sr,z=s*f->size,zr=f->sr*f->size; int16_t *p=f->mem; f->mode=m; if(!p)return; memset(p,0,f->bytes);
  for(int i=0;i<10;i++){dl_t *l=&f->l[i]; l->b=p; l->w=0; l->d=ln(m,i,zr); l->n=l->d+((i==9||i==6)?(int)(120*f->sr/32000):0)+BN+8; p+=l->n;}
  f->unit=d->unit; f->kap=d->kap; f->sc=(float)(d->smear_c*z); f->sa=(float)(d->smear_a*s); f->sw=(float)(d->smear_w*z); f->d2c=(float)(d->d2c*z); f->d2a=(float)(d->d2a*s); f->d1c=(float)(4480*z); f->d1a=(float)(d->d1a*s);
  f->lp[0]=f->lp[1]=0; fx_calc(f); f->krt=f->krt_t; f->klp=f->klp_t; f->drift=f->drift_t; f->dry=f->dry_t; f->wet=f->wet_t; f->send=f->send_t; f->quiet=0; f->rest=0;
}
static int fx_rate(fx_t *f,double sr){
  size_t a=need(0,sr*2),b=need(1,sr*2); if(b>a)a=b; a*=sizeof(int16_t); if(!f->mem||f->bytes<a){free(f->mem); f->mem=(int16_t*)malloc(a); f->bytes=f->mem?a:0;}
  f->sr=sr; f->fade=1; f->hp[0]=f->hp[1]=0; f->meter[0]=f->meter[1]=0; fx_mode(f,f->v[MODE]>=0.5); return f->mem!=NULL;
}
static int fx_init(fx_t *f){memset(f,0,sizeof *f); for(int i=0;i<NP;i++)f->v[i]=P[i].def; f->ph[1]=0.25; f->lfo[0]=1; f->size=1; f->rate=1; f->v[MIX]=1; return fx_rate(f,44100);}
static void fx_free(fx_t *f){free(f->mem); f->mem=NULL;}
__attribute__((unused)) static inline int fx_latency(const fx_t *f){(void)f;return 0;}
#ifdef __ARM_NEON
#include <arm_neon.h>
static void load(const int16_t *b,float *o,float g,int n){int i=0; for(;i+8<=n;i+=8){int16x8_t v=vld1q_s16(b+i); vst1q_f32(o+i,vmulq_n_f32(vcvtq_f32_s32(vmovl_s16(vget_low_s16(v))),g)); vst1q_f32(o+i+4,vmulq_n_f32(vcvtq_f32_s32(vmovl_s16(vget_high_s16(v))),g));} for(;i<n;i++)o[i]=b[i]*g;}
static inline int16_t pack(float x){int32x2_t v=vcvt_s32_f32(vdup_n_f32(x)); return vget_lane_s16(vqmovn_s32(vcombine_s32(v,v)),0);}
static void save(int16_t *b,const float *x,float u,int n){int i=0; for(;i+8<=n;i+=8)vst1q_s16(b+i,vcombine_s16(vqmovn_s32(vcvtq_s32_f32(vmulq_n_f32(vld1q_f32(x+i),u))),vqmovn_s32(vcvtq_s32_f32(vmulq_n_f32(vld1q_f32(x+i+4),u))))); for(;i<n;i++)b[i]=pack(x[i]*u);}
/* w=x+t*g, y=t-w*g */
static void apass(float *x,const float *t,float *w,float g,int n){for(int i=0;i<n;i+=4){float32x4_t a=vld1q_f32(t+i),b=vmlaq_n_f32(vld1q_f32(x+i),a,g); vst1q_f32(w+i,b); vst1q_f32(x+i,vmlsq_n_f32(a,b,g));}}
#else
static inline int16_t pack(float x){return (int16_t)(x>=32767.f?32767:x<=-32768.f?-32768:(int)x);}
static void load(const int16_t *b,float *o,float g,int n){for(int i=0;i<n;i++)o[i]=b[i]*g;}
static void save(int16_t *b,const float *x,float u,int n){for(int i=0;i<n;i++)b[i]=pack(x[i]*u);}
static void apass(float *x,const float *t,float *w,float g,int n){for(int i=0;i<n;i++){w[i]=x[i]+t[i]*g; x[i]=t[i]-w[i]*g;}}
#endif
static void rd(const dl_t *l,float *o,float g,int n){int p=l->w-l->d; if(p<0)p+=l->n; int a=l->n-p; if(a>=n)load(l->b+p,o,g,n); else {load(l->b+p,o,g,a);load(l->b,o+a,g,n-a);}}
static void wr(dl_t *l,const float *x,float u,int n){int a=l->n-l->w; if(a>=n)save(l->b+l->w,x,u,n); else {save(l->b+l->w,x,u,a);save(l->b,x+a,u,n-a);} l->w+=n; if(l->w>=l->n)l->w-=l->n;}
static void ap(fx_t *f,int i,float *x,float g,int n){float t[BN+4],w[BN+4]; rd(&f->l[i],t,1/f->unit,n); apass(x,t,w,g,n); wr(&f->l[i],w,f->unit,n);}
/* the long delay of the other half, read at a gliding distance, then the loop gain and the damping filter */
static void turn(fx_t *f,int i,float d0,float d1,float *x,float *state,int n){
  const dl_t *l=&f->l[i]; const float g=f->krt/f->unit,k=f->klp,st=(d1-d0)/n; float s=*state,d=d0; const int16_t *b=l->b; int N=l->n,w=l->w;
  for(int j=0;j<n;j++){ d+=st; int q=(int)d; float r=d-q; int p=w+j-q; if(p<0)p+=N; else if(p>=N)p-=N; int p1=p?p-1:N-1; float a=b[p],c=b[p1]; s+=k*(x[j]+(a+(c-a)*r)*g-s); x[j]=s; }
  *state=fabsf(s)<1e-20f?0:s;
}
static void ease(float *a,float t){*a+=0.15f*(t-*a); if(fabsf(t-*a)<1e-6f)*a=t;}
static void fx_block(fx_t *f,const float *const *in,float *const *out,int n){
  float x[BN+4],y[BN+4],l0[2]={f->lfo[0],f->lfo[1]}; const float iu=1/f->unit,u=f->unit;
  int m=f->v[MODE]>=0.5; float f0=f->fade; if(m!=f->mode&&f0<=0)fx_mode(f,m); /* faded out: swap */ else if(m!=f->mode){f->fade-=n/(0.012f*(float)f->sr); if(f->fade<0)f->fade=0;} else if(f->fade<1){f->fade+=n/(0.012f*(float)f->sr); if(f->fade>1)f->fade=1;}
  float dr=f->dry,wt=f->wet,sd=f->send; f->dry+=(f->dry_t-dr)*0.2f; f->wet+=(f->wet_t-wt)*0.2f; f->send+=(f->send_t-sd)*0.2f; if(fabsf(f->dry-f->dry_t)<1e-5f)f->dry=f->dry_t;
  ease(&f->krt,f->krt_t); ease(&f->klp,f->klp_t); ease(&f->drift,f->drift_t);
  static const float HZ[2]={0.5f,0.3f}; for(int i=0;i<2;i++){f->ph[i]+=HZ[i]*f->rate*n/f->sr; if(f->ph[i]>=1)f->ph[i]-=1; f->lfo[i]=cosf((float)(2*M_PI*f->ph[i]));}
  float in_pk=0,h0=f->hp[0],h1=f->hp[1],kh=f->khp,ds=(f->send-sd)/n;
  for(int i=0;i<n;i++){float l=in[0][i],r=in[1][i]; if(!(fabsf(l)<1e6f))l=0; if(!(fabsf(r)<1e6f))r=0; float s=l+r,a=fabsf(s); if(a>in_pk)in_pk=a; h0+=kh*(s-h0); s-=h0; h1+=kh*(s-h1); s-=h1; sd+=ds; x[i]=s*sd;}
  f->hp[0]=fabsf(h0)<1e-20f?0:h0; f->hp[1]=fabsf(h1)<1e-20f?0:h1; for(int i=n;i&3;i++)x[i]=0;
  { /* the first diffuser smears itself within a few samples, so it runs one at a time */
    dl_t *l=&f->l[0]; int16_t *b=l->b; int N=l->n,w=l->w,sw=(int)(f->sw+0.5f),dl=l->d; float amp=f->sa*f->drift,g=f->kap; if(amp>f->sc-3)amp=f->sc-3; float d=f->sc+amp*l0[0],st=(f->sc+amp*f->lfo[0]-d)/n;
    for(int i=0;i<n;i++){ d+=st; int q=(int)d; float r=d-q; int p=w-q; if(p<0)p+=N; int p1=p?p-1:N-1; float a=b[p]; a+=(b[p1]-a)*r; p=w-sw; if(p<0)p+=N; b[p]=(int16_t)a;
      p=w-dl; if(p<0)p+=N; float t=b[p]*iu,v=x[i]+t*g; b[w]=pack(v*u); x[i]=t-v*g; if(++w>=N)w=0; }
    l->w=w;
  }
  ap(f,1,x,f->kap,n); ap(f,2,x,f->kap,n); ap(f,3,x,f->kap,n); memcpy(y,x,sizeof y);
  float a2=f->d2a*f->drift,a1=f->d1a*f->drift,pk=0; const float up=f->mode?1.f:2.f;
  turn(f,9,f->d2c+a2*l0[1],f->d2c+a2*f->lfo[1],x,&f->lp[0],n); ap(f,4,x,-f->kap,n); ap(f,5,x,f->kap,n); 
  float o1[BN+4]; memcpy(o1,x,sizeof o1);
  if(f->mode)turn(f,6,f->d1c+a1*l0[0],f->d1c+a1*f->lfo[0],y,&f->lp[1],n); else turn(f,6,(float)f->l[6].d,(float)f->l[6].d,y,&f->lp[1],n);
  wr(&f->l[6],o1,u,n); ap(f,7,y,f->kap,n); ap(f,8,y,-f->kap,n); wr(&f->l[9],y,u,n);
  float dd=(f->dry-dr)/n,w0=wt*f0*up,dw=(f->wet*f->fade*up-w0)/n;
  for(int i=0;i<n;i++){ dr+=dd; w0+=dw; float a=o1[i]*w0,b=y[i]*w0,l=in[0][i],r=in[1][i]; if(!(fabsf(l)<1e6f))l=0; if(!(fabsf(r)<1e6f))r=0; float q=fabsf(a)>fabsf(b)?fabsf(a):fabsf(b); if(q>pk)pk=q; out[0][i]=l*dr+a; out[1][i]=r*dr+b; }
  f->meter[0]=f->meter[1]=pk; if(in_pk==0&&pk<2.5f*iu*wt*up){ if(f->quiet<1<<28)f->quiet+=n; } else f->quiet=0;
  f->rest=f->quiet>(int)(1.5*f->sr); /* only the last step of the memory's resolution is left */
}
__attribute__((unused)) static void fx_process(fx_t *f,float *const *in,float *const *out,int from,int to){
  if(!f->mem){for(int k=0;k<2;k++)memmove(out[k]+from,in[k]+from,(size_t)(to-from)*sizeof(float));return;}
  while(from<to){int n=to-from>BN?BN:to-from; const float *a[2]={in[0]+from,in[1]+from}; float *b[2]={out[0]+from,out[1]+from}; fx_block(f,a,b,n); from+=n;}
}
/* silent in and out: nothing to compute. The next sound starts from empty memory. */
__attribute__((unused)) static int fx_resting(fx_t *f){ if(f->rest&&(f->rest==1||f->mode!=(f->v[MODE]>=0.5))){fx_mode(f,f->v[MODE]>=0.5);f->rest=2;f->fade=1;} f->meter[0]=f->meter[1]=0; return f->rest; }
/* what SAKURA calls */
#include "hazecore.h"
struct haze { fx_t f; };
haze_t *haze_new(double sr){ haze_t *h=(haze_t*)calloc(1,sizeof *h); if(h&&!fx_init(&h->f)){free(h);return NULL;} if(h&&sr!=44100&&!fx_rate(&h->f,sr)){fx_free(&h->f);free(h);return NULL;} return h; }
int haze_rate(haze_t *h,double sr){ return fx_rate(&h->f,sr); }
void haze_free(haze_t *h){ if(h){fx_free(&h->f); free(h);} }
void haze_load(haze_t *h,int clear,double size){ h->f.size=size; h->f.v[MODE]=clear; h->f.fade=1; h->f.hp[0]=h->f.hp[1]=0; fx_mode(&h->f,clear); }
void haze_set(haze_t *h,double decay,double tone,double drift,double rate){ h->f.rate=rate; fx_set(&h->f,DECAY,decay); fx_set(&h->f,TONE,tone); fx_set(&h->f,DRIFT,drift); }
void haze_run(haze_t *h,float *l,float *r,int n){ const float *a[2]={l,r}; float *b[2]={l,r}; fx_block(&h->f,a,b,n); }
int haze_quiet(const haze_t *h){ return h->f.rest; }
