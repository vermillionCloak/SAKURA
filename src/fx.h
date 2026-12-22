#pragma once
/* SAKURA: reverb and echoes in the manner of the Sega Saturn's effects chip (Yamaha YMF292-F, "SCSP").
   The four original effect programs (Hall, Reflect, Ping-Pong and Chorus) are ported from Echo of Saturn by notadvlpr, https://github.com/notadvlpr/echo-of-saturn (MIT).
   The chip's 16-bit floating memory format follows MAME's scspdsp.cpp, copyright ElSemi and R. Belmont (BSD-3-Clause). See LICENSES.txt.
   Changed and added in December 2026 by vcloak: whole-number maths, stereo into the reverbs, the Room, Plate and Cavern settings, pre-delay, low cut.
   No program from Sega or from any game is in here.
   Haze Dusk and Haze Clear are the two reverbs of HAZE, after Emilie Gillet's Clouds and Beads (MIT), in hazecore.c. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hazecore.h"
#define NP 12
enum {PROG,MEM,DECAY,DAMP,DEPTH,MIX,RATE,DRIVE,PRED,LCUT,GRAIN,OUT};
typedef struct { const char *name; double min,max,def; int kind; } qp_t; /* 0 plain, 1 with a centre, 2 steps, 3 a rate as 0..1 */
static const qp_t P[NP]={{"Program",0,8,0,2},{"Memory",0,3,1,2},{"Decay",0,1,0.7,0},{"Damping",0,1,0.4,0},{"Movement",0,1,0.3,0},{"Mix",0,1,0.35,0},
 {"Rate",0,1,0.433,3},{"Drive",-12,24,0,1},{"Pre Delay",0,200,0,0},{"Low Cut",0,3,0,2},{"Grain",0,2,0,2},{"Output",-24,12,0,1}};
#define NPR 9
enum {HALL,ROOM,PLATE,CAVERN,REFLECT,PINGPONG,CHORUS,DUSK,CLEAR};
static const char *const PN[NPR]={"Hall","Room","Plate","Cavern","Reflect","Ping-Pong","Chorus","Haze Dusk","Haze Clear"},*const MN[4]={"8K","16K","32K","64K"},*const LC[4]={"Off","120 Hz","250 Hz","500 Hz"},*const GN[3]={"Saturn","16-bit","Clean"};
static const float LCF[4]={0,120,250,500};
/* the reverbs: four delay lines (samples at 16K), four smearing stages and how strongly those work (of 4096); then level trims for all programs */
static const int16_t LEN[4][4]={{1487,1823,2213,2657},{547,691,823,967},{947,1187,1459,1777},{2917,3307,3631,3989}},DIF[4][4]={{13,17,25,33},{11,19,29,41},{37,53,71,97},{23,43,67,109}},DG[4]={2531,2300,2900,2700};
static const float TRIM[NPR]={0.85f,0.85f,0.85f,0.85f,1.8f,1,1.35f,2.2f,2.2f};
static double rate_hz(double v){return 0.05*pow(160,v);} /* 0.05 to 8 Hz */
static float two(float x){ if(x<-60)x=-60; if(x>60)x=60; int i=(int)x; if(x<i)i--; float f=x-i; union{float f;int32_t i;}u; u.f=1.f+f*(0.6931472f+f*(0.24022651f+f*(0.05550331f+f*(0.00961653f+f*(0.00134277f+f*0.00015774f))))); u.i+=i*(1<<23); return u.f; }
static float sin1(float x){ float q=x*x; return x*(1+q*(-0.16666667f+q*(0.0083333333f+q*(-0.00019841270f+q*(2.7557319e-6f-q*2.5052108e-8f))))); } /* up to a quarter turn */
#define CTL 16
#define RAM 65536
#define PDN (1<<14)
#define TN 128
typedef struct { int32_t ram[RAM]; float pd[2][PDN]; int32_t tmp[2][4][TN],et[256]; double v[NP],sr,ph; uint32_t wp,pw,tp; int was,prog,mem,left,snap,clr,quiet,mask,quart,len[8]; int32_t lp[4],c[8]; float fade,dry,wet,ddry,dwet,hz1[2],hk,pdl,drv,ddrv,dec,damp,dep,mix,lsin,ms,dms,dc[2],dcg,lev_in,lev_wet,out_pk; haze_t *hz; } fx_t;
static double fit(int id,double v){ if(!(v>=P[id].min))v=P[id].min; if(v>P[id].max)v=P[id].max; return P[id].kind==2?floor(v+0.5):v; }
static void fx_set(fx_t *f,int id,double v){ if(id>=0&&id<NP)f->v[id]=fit(id,v); }
/* ---- the chip's number handling: 24-bit words, 13-bit coefficients with 12 bits after the point ---- */
#ifdef __arm__
static inline int32_t s24(int32_t x){int32_t r; __asm__("ssat %0,#24,%1":"=r"(r):"r"(x)); return r;}
#else
static inline int32_t s24(int32_t x){return x>8388607?8388607:x<-8388608?-8388608:x;}
#endif
static inline int32_t mac(int32_t x,int32_t c){return (int32_t)(((int64_t)x*c)>>12);}
/* a word on its way through 16-bit sound memory, in the chip's floating format: a sign, 4 bits of exponent and 11 of mantissa */
static inline int32_t grain(int32_t v){
  int32_t m=v^(v>>31); int e=m?__builtin_clz((uint32_t)m)-9:23; if(e>11)e=11; int s=11-e; return v&-(1<<s); /* drops what lies below the 12 leading bits */
}
static int32_t co(float x){ int32_t q=(int32_t)floorf(x*4096); return q<-4096?-4096:q>4095?4095:q; }
static void load(fx_t *f){
  f->prog=(int)f->v[PROG]; f->mem=(int)f->v[MEM]; int n=8192<<f->mem; f->mask=n-1; f->quart=n>>2;
  if(f->prog>=DUSK&&f->hz){ static const float Z[4]={0.5f,1,1.5f,2}; haze_load(f->hz,f->prog==CLEAR,Z[f->mem]); }
  if(f->prog<=CAVERN)for(int i=0;i<4;i++)f->len[i]=(LEN[f->prog][i]*n)>>14; else if(f->prog==PINGPONG)for(int i=0;i<4;i++)f->len[i]=(2205*(i+1)*(n>>10))>>4;
}
static void coefs(fx_t *f){
  if(f->prog>=DUSK){ /* HAZE's own settings sit at 40 % damping, 30 % movement and the default rate */
    double d=f->dec,h=f->damp,m=f->dep; if(f->hz)haze_set(f->hz,d*d,h<.4?.5+(.4-h)*1.25:.5-(h-.4)/1.2,m<.3?m/.6:.5+(m-.3)/1.4,two(7.3219281f*(float)(f->v[RATE]-.433))); return; }
  float d=f->dec*.98f,h=f->damp; int32_t *c=f->c;
  switch(f->prog){
    case REFLECT: c[2]=co(d*.65f);c[3]=co(1-h*.85f);c[4]=co(h*.85f); break;
    case PINGPONG: c[2]=co(d*.94f);c[3]=co(1-h*.88f);c[4]=co(h*.88f); break;
    case CHORUS: c[2]=co(d*.88f);c[3]=co(1-h*.80f);c[4]=co(h*.80f); break;
    default: c[2]=co(d*.96f);c[3]=co(1-h*.85f);c[4]=co(h*.85f);
  }
}
static void fx_clear(fx_t *f){ memset(f->ram,0,sizeof f->ram); memset(f->pd,0,sizeof f->pd); memset(f->tmp,0,sizeof f->tmp); memset(f->et,0,sizeof f->et); memset(f->lp,0,sizeof f->lp); f->hz1[0]=f->hz1[1]=f->dc[0]=f->dc[1]=0; f->left=0; f->snap=1; f->clr=0; f->quiet=1<<30; f->ph=0; f->lev_in=f->lev_wet=f->out_pk=0; load(f); }
static void fx_rate(fx_t *f,double sr){f->sr=sr; if(!f->hz)f->hz=haze_new(sr); else if(!haze_rate(f->hz,sr)){haze_free(f->hz);f->hz=NULL;} f->dcg=(float)(6.2831853*3/sr); fx_clear(f);}
static void fx_init(fx_t *f){memset(f,0,sizeof *f); for(int i=0;i<NP;i++)f->v[i]=P[i].def; fx_rate(f,44100);}
static void fx_free(fx_t *f){haze_free(f->hz); f->hz=NULL;}
static inline int fx_latency(const fx_t *f){(void)f;return 0;}
static float glide(float a,double t,float k){ float d=(float)t-a; return fabsf(d)<2e-4f?(float)t:a+k*d; }
static void fx_control(fx_t *f){
  const double *v=f->v; int snap=f->snap; f->snap=0; const int len=f->prog>=DUSK?64:CTL; const float k=snap?1:.06f,iq=1.f/len; int other=(int)v[PROG]!=f->prog||(int)v[MEM]!=f->mem;
  /* another program or memory size: dip, wipe the memory a little at a time, and come back */
  if(snap){ if(other)load(f); f->fade=1; }
  else if(f->clr>0){ f->clr--; memset((char*)f->ram+(size_t)f->clr*(sizeof f->ram/32),0,sizeof f->ram/32); f->fade=0; if(!f->clr){memset(f->tmp,0,sizeof f->tmp);memset(f->et,0,sizeof f->et);memset(f->lp,0,sizeof f->lp);} }
  else if(other){ f->fade-=.12f; if(f->fade<=0){f->fade=0; f->clr=32; load(f);} }
  else if(f->fade<1){ f->fade+=.05f; if(f->fade>1)f->fade=1; }
  f->dec=glide(f->dec,v[DECAY],k); f->damp=glide(f->damp,v[DAMP],k); f->dep=glide(f->dep,v[DEPTH],k); f->mix=glide(f->mix,v[MIX],k); coefs(f);
  f->ph+=(double)(.05f*two(7.3219281f*(float)v[RATE]))*CTL/f->sr; if(f->ph>=1)f->ph-=1; float x=(float)f->ph; x=x<.25f?x:x<.75f?.5f-x:x-1; f->lsin=sin1(x*6.2831853f);
  float sw=f->prog==CHORUS?(f->mem?320.f:55.f):f->prog==PINGPONG?8.f:f->prog==REFLECT?12.f:14.f,t=f->lsin*f->dep*sw; if(snap)f->ms=t; f->dms=(t-f->ms)*iq;
  f->pdl+=(snap?1:.02f)*((float)(v[PRED]*.001*f->sr)-f->pdl); float hz=LCF[(int)v[LCUT]]; f->hk=hz>0?1-two(-9.0647203f*hz/(float)f->sr):0;
  float m=f->mix,o=two((float)v[OUT]*.166096405f),dry=(m<.5f?1:2-2*m)*o,wet=(m<.5f?2*m:1)*f->fade*o*TRIM[f->prog]*(f->prog>=DUSK?1:1.f/8388608),drv=two((float)v[DRIVE]*.166096405f)*(f->prog>=DUSK?1:8388607.f); if(f->prog!=f->was){f->was=f->prog;f->drv=drv;f->wet=wet;} /* the two kinds of program count in different units */ if(snap){f->dry=dry;f->wet=wet;f->drv=drv;}
  f->ddry=(dry-f->dry)*iq; f->dwet=(wet-f->wet)*iq; f->ddrv=(drv-f->drv)*iq; f->left=len;
}
static inline int32_t in24(float x){ return x>=8388607.f?8388607:x<=-8388608.f?-8388608:(int32_t)(x+(x<0?-.5f:.5f)); }
static inline int32_t rd(const fx_t *f,int a){return f->ram[(f->wp-(uint32_t)a)&(uint32_t)f->mask];}
static inline void wr(fx_t *f,int a,int32_t x,int g){ x=s24(x); f->ram[(f->wp+(uint32_t)a)&(uint32_t)f->mask]=g==0?grain(x):g==1?x&~255:x; }
static inline int32_t rdi(const fx_t *f,float d){ int i=(int)d; if(d<(float)i)i--; int32_t q=(int32_t)((d-(float)i)*4096),a=rd(f,i),b=rd(f,i+1); return a+mac(b-a,q); } /* between two samples, by the chip's 12-bit fraction */
/* one sample through the chosen program */
static inline __attribute__((always_inline)) void prog(fx_t *f,const int pr,const int g,int32_t L,int32_t R,float ms,int32_t *ol,int32_t *or_){
  const int32_t *c=f->c; int32_t *lp=f->lp; const int Q=f->quart; const int *n=f->len;
  if(pr<=CAVERN){
    const int32_t dg=DG[pr]; int32_t a[2]={L,R}; const uint32_t t=f->tp;
    for(int s=0;s<4;s++){ const uint32_t j=(t-(uint32_t)DIF[pr][s])&(TN-1); for(int h=0;h<2;h++){int32_t *b=f->tmp[h][s],d=b[j],x=s24(a[h]+mac(d,dg)); b[t]=x; a[h]=s24(d+mac(x,-dg-1));} }
    int32_t m0=rdi(f,(float)n[0]+ms),m1=rd(f,n[1]-Q),m2=rdi(f,(float)(n[2]-2*Q)-ms),m3=rd(f,n[3]-3*Q);
    m0=lp[0]=s24(mac(m0,c[3])+mac(lp[0],c[4])); m1=lp[1]=s24(mac(m1,c[3])+mac(lp[1],c[4])); m2=lp[2]=s24(mac(m2,c[3])+mac(lp[2],c[4])); m3=lp[3]=s24(mac(m3,c[3])+mac(lp[3],c[4]));
    const int32_t p=m0+m1,q=m0-m1,r=m2+m3,u=m2-m3;
    wr(f,0,a[0]+mac((p+r)>>1,c[2]),g); wr(f,Q,a[1]+mac((q+u)>>1,c[2]),g); wr(f,2*Q,a[0]+mac((p-r)>>1,c[2]),g); wr(f,3*Q,a[1]+mac((q-u)>>1,c[2]),g);
    *ol=s24(m0+m2-(m1>>1)); *or_=s24(m1+m3-(m0>>1));
  } else if(pr==CHORUS){
    const float base=f->mem?480.f:65.f; float dl=base+ms,dr=base-ms; if(dl<2)dl=2; if(dr<2)dr=2; int32_t a=rdi(f,dl),b=rdi(f,dr-(float)(2*Q));
    a=lp[0]=s24(mac(a,c[3])+mac(lp[0],c[4])); b=lp[1]=s24(mac(b,c[3])+mac(lp[1],c[4])); wr(f,0,L+mac(a,c[2]),g); wr(f,2*Q,R+mac(b,c[2]),g); *ol=s24(mac(a,2895)+(L>>1)); *or_=s24(mac(b,2895)+(R>>1));
  } else if(pr==PINGPONG){
    const int H=2*Q; int32_t a=rdi(f,(float)n[0]+ms),b=rdi(f,(float)(n[1]-H)-ms),d=rdi(f,(float)n[2]+ms),e=rdi(f,(float)(n[3]-H)-ms);
    lp[0]=s24(mac(e,c[3])+mac(lp[0],c[4])); lp[1]=s24(mac(d,c[3])+mac(lp[1],c[4])); wr(f,0,L+mac(lp[1],c[2]),g); wr(f,H,R+mac(lp[0],c[2]),g); *ol=s24(mac(a,3481)+mac(d,2252)); *or_=s24(mac(b,2867)+mac(e,1843));
  } else {
    int32_t m=(L>>1)+(R>>1),l=s24(mac(rd(f,211)-rd(f,479)+rd(f,853)-rd(f,1361),1433)),r=s24(mac(rd(f,337)-rd(f,643)+rd(f,1091)-rd(f,1667),1433));
    const float dd=24+ms; const int i=(int)dd; const int32_t q=(int32_t)((dd-(float)i)*4096),x0=f->et[(f->tp-(uint32_t)i)&255],x1=f->et[(f->tp-(uint32_t)i-1)&255],d=s24(x0+mac(x1-x0,q)),x=s24((l>>1)+(r>>1)+mac(d,2252)); f->et[f->tp&255]=x;
    lp[0]=s24(mac(s24(d+mac(x,-2253)),c[3])+mac(lp[0],c[4])); wr(f,0,m+mac(lp[0],c[2]),g); *ol=s24(l+(lp[0]>>1)); *or_=s24(r-(lp[0]>>1));
  }
}
static __attribute__((noinline)) void run(fx_t *f,float *const *in,float *const *out,int i,const int e,const int pr,const int g){
  const float hk=f->hk,pd=f->pdl,dcg=f->dcg; float dry=f->dry,wet=f->wet,drv=f->drv,ms=f->ms,li=f->lev_in,lw=f->lev_wet,pk=f->out_pk; const uint32_t pi_=(uint32_t)pd; const float pf=pd-(float)pi_; const int dead=f->clr>0;
  for(;i<e;i++){
    float a=in[0][i],b=in[1][i]; if(!(fabsf(a)<1e4f))a=0; if(!(fabsf(b)<1e4f))b=0; float m=fabsf(a)>fabsf(b)?fabsf(a):fabsf(b); if(m>li)li=m; f->quiet=m>0?0:f->quiet<1<<30?f->quiet+1:f->quiet;
    uint32_t w=f->pw=(f->pw+1)&(PDN-1); f->pd[0][w]=a;f->pd[1][w]=b; const float *p0=f->pd[0],*p1=f->pd[1]; uint32_t x0=(w-pi_)&(PDN-1),x1=(w-pi_-1)&(PDN-1); float l=p0[x0]+pf*(p0[x1]-p0[x0]),t=p1[x0]+pf*(p1[x1]-p1[x0]);
    if(hk>0){f->hz1[0]+=(l-f->hz1[0])*hk; l-=f->hz1[0]; f->hz1[1]+=(t-f->hz1[1])*hk; t-=f->hz1[1];}
    dry+=f->ddry; wet+=f->dwet; drv+=f->ddrv; ms+=f->dms; int32_t ol=0,or_=0; if(!dead){prog(f,pr,g,in24(l*drv),in24(t*drv),ms,&ol,&or_); f->wp++; f->tp=(f->tp+1)&(pr==REFLECT?255:TN-1);}
    l=(float)ol; t=(float)or_; f->dc[0]+=(l-f->dc[0])*dcg; f->dc[1]+=(t-f->dc[1])*dcg; l=(l-f->dc[0])*wet; t=(t-f->dc[1])*wet; /* the chip's rounding always leans down: take that offset off */
    m=fabsf(l)>fabsf(t)?fabsf(l):fabsf(t); if(m>pk)pk=m; if(m>lw)lw=m; out[0][i]=a*dry+l; out[1][i]=b*dry+t;
  }
  f->dry=dry;f->wet=wet;f->drv=drv;f->ms=ms;f->lev_in=li;f->lev_wet=lw;f->out_pk=pk;
}
/* the same for the two Haze programs, a block at a time */
static void run_h(fx_t *f,float *const *in,float *const *out,int i,const int e){
  float x[68],y[68]; const float hk=f->hk,pd=f->pdl; const uint32_t pi_=(uint32_t)pd; const float pf=pd-(float)pi_; float li=f->lev_in,lw=f->lev_wet,pk=f->out_pk; const int n=e-i;
  for(int j=0;j<n;j++){
    float a=in[0][i+j],b=in[1][i+j]; if(!(fabsf(a)<1e4f))a=0; if(!(fabsf(b)<1e4f))b=0; float m=fabsf(a)>fabsf(b)?fabsf(a):fabsf(b); if(m>li)li=m; f->quiet=m>0?0:f->quiet<1<<30?f->quiet+1:f->quiet;
    uint32_t w=f->pw=(f->pw+1)&(PDN-1); f->pd[0][w]=a;f->pd[1][w]=b; const float *p0=f->pd[0],*p1=f->pd[1]; uint32_t x0=(w-pi_)&(PDN-1),x1=(w-pi_-1)&(PDN-1); float l=p0[x0]+pf*(p0[x1]-p0[x0]),t=p1[x0]+pf*(p1[x1]-p1[x0]);
    if(hk>0){f->hz1[0]+=(l-f->hz1[0])*hk; l-=f->hz1[0]; f->hz1[1]+=(t-f->hz1[1])*hk; t-=f->hz1[1];}
    f->drv+=f->ddrv; l*=f->drv; t*=f->drv; l=l>1?1:l<-1?-1:fabsf(l)<1e-9f?0:l; t=t>1?1:t<-1?-1:fabsf(t)<1e-9f?0:t; x[j]=l; y[j]=t;
  }
  if(f->hz&&!f->clr)haze_run(f->hz,x,y,n); else for(int j=0;j<n;j++)x[j]=y[j]=0;
  for(int j=0;j<n;j++){ f->dry+=f->ddry; f->wet+=f->dwet; float l=x[j]*f->wet,t=y[j]*f->wet,a=in[0][i+j],b=in[1][i+j]; if(!(fabsf(a)<1e4f))a=0; if(!(fabsf(b)<1e4f))b=0; float m=fabsf(l)>fabsf(t)?fabsf(l):fabsf(t); if(m>pk)pk=m; if(m>lw)lw=m; out[0][i+j]=a*f->dry+l; out[1][i+j]=b*f->dry+t; }
  f->lev_in=li;f->lev_wet=lw;f->out_pk=pk;
}
#define RUN(p) case p: if(g==0)run(f,in,out,i,i+n,p,0); else if(g==1)run(f,in,out,i,i+n,p,1); else run(f,in,out,i,i+n,p,2); break;
static void fx_process(fx_t *f,float *const *in,float *const *out,int from,int to){
  f->out_pk=f->out_pk<1e-12f?0:f->out_pk*.98f;
  for(int i=from;i<to;){ if(f->left<=0)fx_control(f); int n=to-i<f->left?to-i:f->left; f->left-=n; const int g=(int)f->v[GRAIN];
    switch(f->prog){RUN(HALL)RUN(ROOM)RUN(PLATE)RUN(CAVERN)RUN(REFLECT)RUN(PINGPONG)RUN(CHORUS) default: run_h(f,in,out,i,i+n);} i+=n; }
}
/* silent for longer than the longest echo, and nothing left ringing */
static int fx_settled(const fx_t *f){return f->quiet>150000&&(f->prog>=DUSK?!f->hz||haze_quiet(f->hz):f->out_pk<4e-5f)&&f->clr==0&&f->fade>=1;}
static void fx_text(int id,double v,char *o,int n){
  if(id<0||id>=NP){o[0]=0;return;} int i=(int)fit(id,v);
  switch(id){
    case PROG: snprintf(o,n,"%s",PN[i]); return; case MEM: snprintf(o,n,"%s",MN[i]); return; case LCUT: snprintf(o,n,"%s",LC[i]); return; case GRAIN: snprintf(o,n,"%s",GN[i]); return;
    case PRED: snprintf(o,n,v<9.95?"%.1f ms":"%.0f ms",v); return; case RATE: snprintf(o,n,"%.2f Hz",rate_hz(v)); return;
    case DRIVE: case OUT: if(fabs(v)<0.05)v=0; snprintf(o,n,v>0?"+%.1f dB":"%.1f dB",v); return;
    default: snprintf(o,n,"%d %%",(int)(v*100+.5));
  }
}
static void fx_text_in(int id,double v,int prog,char *o,int n){ if(id==GRAIN&&prog>=DUSK)snprintf(o,n,"%s",prog==DUSK?"12-bit":"16-bit"); else fx_text(id,v,o,n); } /* the Haze programs have a grain of their own */
static int fx_parse(int id,const char *s,double *v){
  const char *const *L=id==PROG?PN:id==MEM?MN:id==LCUT?LC:id==GRAIN?GN:0; char *e; if(id<0||id>=NP)return 0;
  if(L){for(int i=0;i<=(int)P[id].max;i++)if(!strcmp(s,L[i])){*v=i;return 1;}return 0;}
  double x=strtod(s,&e); if(e==s)return 0; *v=id==RATE?log((x<.05?.05:x)/.05)/log(160):id==PRED||id==DRIVE||id==OUT?x:x/100; return 1;
}
