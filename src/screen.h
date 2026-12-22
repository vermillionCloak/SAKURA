#pragma once
/* The touch screen page: 780 x 285, six controls lined up with the six encoders. */
#include <math.h>
#include <string.h>
#include "fx.h"
#include "font.h"
#include "sixteen/screen.h"
#define SW 780
#define SH 285
#define CW 130
#define CY 148
#define TXT 0xfaf0f3u
#define DIM 0xb39ba4u
#define ACC 0xf59ab8u
#define HOT 0x86c5a0u
#define BG 0x170f14u
#define CELL 0x281b23u
#define TRK 0x4d3642u
#define GY 42
#define GX0 20
#define GW 740
#define GH 100
#define HN 185 /* four pixels each */
#define TABX 500
#define TABW 130
#define PAGES 2
#define PAD 100
static const char *const PAGE[PAGES]={"Effect","More"};
static const int ORDER[PAGES][8]={{PROG,MEM,DECAY,DAMP,DEPTH,MIX,GRAIN,OUT},{RATE,DRIVE,PRED,LCUT,GRAIN,OUT,PROG,MIX}};
#define KNY 213
#define KNR 29
typedef struct { uint32_t *px; int st,x0,y0,x1,y1; } cv_t; /* drawing is clipped to x0..x1, y0..y1 */
static inline void blend(cv_t *c,int x,int y,uint32_t rgb,int a){
  if(x<c->x0||y<c->y0||x>=c->x1||y>=c->y1||a<=0)return; uint32_t *p=c->px+y*c->st+x,d=*p,o=0xff000000u; if(a>255)a=255;
  for(int s=0;s<24;s+=8){int q=(int)(d>>s&255),r=(int)(rgb>>s&255); o|=(uint32_t)(q+(r-q)*a/255)<<s;} *p=o;
}
static void box(cv_t *c,int x,int y,int w,int h,uint32_t rgb){
  int x1=x+w<c->x1?x+w:c->x1,y1=y+h<c->y1?y+h:c->y1; if(x<c->x0)x=c->x0; if(y<c->y0)y=c->y0;
  for(;y<y1;y++)for(int i=x;i<x1;i++)c->px[y*c->st+i]=0xff000000u|rgb;
}
static int width(const fnt_t *f,const char *s){int w=0; for(;*s;s++)if(*s>31&&*s<127)w+=f->g[*s-32].adv; return w;}
static void text(cv_t *c,const fnt_t *f,int x,int base,const char *s,uint32_t rgb){
  for(;*s;s++){ if(*s<32||*s>126)continue; const gl_t *g=&f->g[*s-32]; const unsigned char *b=f->b+g->off;
    for(int j=0;j<g->h;j++)for(int i=0;i<g->w;i++)blend(c,x+g->x+i,base+g->y+j,rgb,b[j*g->w+i]); x+=g->adv; }
}
static void textc(cv_t *c,const fnt_t *f,int cx,int base,const char *s,uint32_t rgb){text(c,f,cx-width(f,s)/2,base,s,rgb);}
#define A0 (-2.356194f)
#define ASPAN 4.712389f
/* knob: angles run clockwise from straight up, -135 to +135 degrees */
static void knob(cv_t *c,int cx,int cy,float n,int bip,uint32_t col){
  float at=A0+ASPAN*n,am=bip?0:A0,lo=at<am?at:am,hi=at<am?am:at,sx=sinf(at),sy=-cosf(at);
  for(int y=cy-KNR-2;y<=cy+KNR+2;y++)for(int x=cx-KNR-2;x<=cx+KNR+2;x++){
    float dx=(float)(x-cx),dy=(float)(y-cy),r=sqrtf(dx*dx+dy*dy),e=4.f-fabsf(r-(KNR-3)); /* ring, 7 px wide */
    if(e>0){ if(e>1)e=1; float a=atan2f(dx,-dy),k;
      k=(ASPAN/2-fabsf(a))*r+.5f; if(k>0)blend(c,x,y,TRK,(int)(255*e*(k<1?k:1)));
      k=(a-lo<hi-a?a-lo:hi-a)*r+.5f; if(k>0&&hi-lo>.02f)blend(c,x,y,col,(int)(255*e*(k<1?k:1))); }
    float t=dx*sx+dy*sy,d=2.2f-fabsf(dx*sy-dy*sx),q=t-9<23-t?t-9:23-t; if(q<d)d=q; if(d>0)blend(c,x,y,TXT,(int)(255*(d<1?d:1)));
  }
}
typedef struct { double shown[NP]; unsigned char in[HN],rv[HN]; int busy,page,redo,drag; double val; int ty,moved; long tap_ms; int tap_id; uint32_t last; } scr_t;
/* a peak level as pixels, -60 to 0 dB */
static int height(float a){ if(a<1.1e-3f)return 0; union{float f;int32_t i;}u; u.f=a; int e=(u.i>>23)-127; u.i=(u.i&0x7fffff)|0x3f800000; float m=u.f,d=6.0206f*((float)e+(m-1)*(1.3465f-.3465f*m)); int y=(int)((d+60)*(GH-4)/60); return y<0?0:y>GH-4?GH-4:y; }
/* a small five-petalled blossom */
static void blossom(cv_t *c,int cx,int cy,float R){
  for(int y=-(int)R-1;y<=(int)R+1;y++)for(int x=-(int)R-1;x<=(int)R+1;x++){ float r=sqrtf((float)(x*x+y*y)),a=atan2f((float)x,(float)-y)*(5/6.2831853f); a-=floorf(a); float t=fabsf(a-.5f)*2,e=R*(1-.62f*t*t*t*t-.0f)*(a>.46f&&a<.54f?.86f:1); /* petals, each with a notch */
    float d=e-r+.5f; if(d>0)blend(c,cx+x,cy+y,r<R*.24f?0xffe7a3u:r<R*.5f?0xee7fa4u:0xffc4d6u,(int)(255*(d<1?d:1))); }
}
static void draw_top(cv_t *c,int page){
  box(c,0,0,SW,GY,BG); blossom(c,34,21,14); int x=56; for(const char *t="SAKURA";*t;t++){char q[2]={*t,0}; text(c,&FN_L,x,30,q,TXT); x+=width(&FN_L,q)+3;}
  for(int i=0;i<PAGES;i++){int on=i==page; box(c,TABX+i*TABW+4,6,TABW-8,28,on?ACC:CELL); textc(c,&FN_M,TABX+i*TABW+TABW/2,26,PAGE[i],on?BG:DIM);}
}
/* the last few seconds: what goes in, and the effect behind it. The dot sets the decay and the damping */
static void draw_history(cv_t *c,const scr_t *u,const double *v,int held){
  box(c,GX0,GY,GW,GH,CELL); for(int i=1;i<4;i++)box(c,GX0+i*GW/4,GY,1,GH,TRK); box(c,GX0,GY+GH/2,GW,1,TRK);
  for(int i=0;i<HN;i++){int x=GX0+i*4,a=u->in[i],b=u->rv[i]; if(b)box(c,x,GY+GH-b,3,b,0x7a3f58u); if(b>1)box(c,x,GY+GH-b,3,2,ACC); if(a)box(c,x+1,GY+GH-a,1,a,HOT);}
  int R=held?11:7,x=GX0+12+(int)(v[DAMP]*(GW-24)),y=GY+GH-12-(int)(v[DECAY]*(GH-24)); text(c,&FN_S,GX0+6,GY+14,"Decay",DIM); text(c,&FN_S,GX0+GW-6-width(&FN_S,"Damping"),GY+GH-6,"Damping",DIM);
  for(int j=-R;j<=R;j++)for(int i=-R;i<=R;i++){float d=R-sqrtf((float)(i*i+j*j)); if(d>0)blend(c,x+i,y+j,d>2.2f?BG:TXT,(int)(255*(d<1?d:1)));}
}
/* how far round a knob stands. One that goes both ways from zero has zero at the top, even when it reaches further one way than the other */
static float place(const qp_t *q,double v){ if(q->kind==1&&q->min<0&&q->max>0)return (float)(v<0?.5-.5*v/q->min:.5+.5*v/q->max); return (float)((v-q->min)/(q->max-q->min)); }
static void draw_cell(cv_t *c,int i,int id,const double *all,int active){
  int x=i*CW,cx=x+CW/2; char t[24]; double v=all[id]; const qp_t *q=&P[id];
  box(c,x,CY,CW,SH-CY,BG); box(c,x+4,CY,CW-8,SH-CY-4,active?0x3b2833u:CELL); textc(c,&FN_M,cx,CY+20,q->name,DIM); fx_text(id,v,t,24);
  if(id==PROG){ int n=(int)v; textc(c,&FN_M,cx,206,t,TXT); for(int j=0;j<NPR;j++)box(c,cx-NPR*6+j*12+1,218,9,4,j==n?ACC:TRK); box(c,x+10,232,CW/2-13,42,TRK); box(c,cx+3,232,CW/2-13,42,TRK); textc(c,&FN_L,x+10+(CW/2-13)/2,260,"<",TXT); textc(c,&FN_L,cx+3+(CW/2-13)/2,260,">",TXT); return; }
  if(id==GRAIN&&all[PROG]>=DUSK){ textc(c,&FN_L,cx,220,all[PROG]==DUSK?"12-bit":"16-bit",TXT); textc(c,&FN_S,cx,270,"fixed",DIM); return; } /* the Haze programs bring their own memory */
  if(q->kind==2){ int n=(int)q->max+1; textc(c,&FN_L,cx,220,t,TXT); for(int j=0;j<n;j++)box(c,cx-n*9+j*18+3,236,12,5,j==(int)v?ACC:TRK); textc(c,&FN_S,cx,270,"tap to change",DIM); return; }
  textc(c,&FN_L,cx,272,t,TXT); knob(c,cx,KNY,place(q,v),q->kind==1,id==DEPTH||id==RATE?HOT:ACC);
}
