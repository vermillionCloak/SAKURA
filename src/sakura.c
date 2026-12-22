/* SAKURA, by vcloak: reverb and echoes in the manner of the Sega Saturn's effects chip, as a CLAP effect for the TORAIZ SP-16 running DriftOS, with its own touch screen page.
   Ported from Echo of Saturn, with the memory format as in MAME (see fx.h and LICENSES.txt). */
#include <clap/clap.h>
#include <stdatomic.h>
#include <sys/time.h>
#include "screen.h"
/* the unit's glibc is 2.13: ask for the original versions of the maths functions that were updated later */
#if defined(__arm__)&&defined(__linux__)
__asm__(".symver exp,exp@GLIBC_2.4\n.symver pow,pow@GLIBC_2.4\n.symver expf,expf@GLIBC_2.4\n.symver exp2f,exp2f@GLIBC_2.4\n.symver exp2,exp2@GLIBC_2.4\n.symver log2,log2@GLIBC_2.4\n.symver logf,logf@GLIBC_2.4\n.symver log,log@GLIBC_2.4\n");
#endif
enum { G_BEGIN=1,G_VALUE=2,G_END=4 };
typedef struct { clap_plugin_t plugin; fx_t f; const clap_host_t *host; const sixteen_host_screen_t *hs; const clap_host_params_t *hp; const clap_host_remote_controls_t *hr;
  _Atomic double ui[NP];              /* the settings as shown and saved; the sound engine keeps its own copy */
  atomic_int load;                    /* a project or preset was loaded: the engine takes over all of ui[] */
  atomic_uint todo[NP];               /* screen -> audio thread: what happened to each control; only the latest value counts, so it cannot fill up */
  _Atomic float live[2]; atomic_int want; unsigned still; atomic_int open; unsigned since; int loud; double sr; scr_t s; } P_;
#define SELF(x) ((P_*)(x)->plugin_data)
static void redraw(P_ *p){ if(p->hs&&atomic_load_explicit(&p->open,memory_order_relaxed))p->hs->request_redraw(p->host); }
static void take(P_ *p){ if(atomic_exchange(&p->load,0))for(int i=0;i<NP;i++)fx_set(&p->f,i,atomic_load(&p->ui[i])); }
static int event(P_ *p,const clap_event_header_t *h){
  if(h->space_id!=CLAP_CORE_EVENT_SPACE_ID)return 0;
  if(h->type==CLAP_EVENT_PARAM_GESTURE_BEGIN){ clap_id id=((const clap_event_param_gesture_t*)(const void*)h)->param_id; if(id<NP)atomic_store(&p->want,(int)id+1); return 1; } /* a hand on an encoder: show its page */
  if(h->type!=CLAP_EVENT_PARAM_VALUE)return 0;
  const clap_event_param_value_t *e=(const void*)h; if(e->param_id>=NP)return 0;
  double v=fit((int)e->param_id,e->value); atomic_store(&p->ui[e->param_id],v); fx_set(&p->f,(int)e->param_id,v); return 1;
}
static void gesture(const clap_output_events_t *out,uint16_t type,int id){
  clap_event_param_gesture_t e={{sizeof e,0,CLAP_CORE_EVENT_SPACE_ID,type,0},(clap_id)id}; if(out)out->try_push(out,&e.header);
}
static void drain(P_ *p,const clap_output_events_t *out){
  for(int i=0;i<NP;i++){
    if(!atomic_load_explicit(&p->todo[i],memory_order_relaxed))continue;
    unsigned w=atomic_exchange(&p->todo[i],0);
    if(w&G_BEGIN)gesture(out,CLAP_EVENT_PARAM_GESTURE_BEGIN,i);
    if(w&G_VALUE){ double v=atomic_load(&p->ui[i]); clap_event_param_value_t e={{sizeof e,0,CLAP_CORE_EVENT_SPACE_ID,CLAP_EVENT_PARAM_VALUE,0},(clap_id)i,NULL,-1,-1,-1,-1,v}; fx_set(&p->f,i,v); if(out)out->try_push(out,&e.header); }
    if(w&G_END)gesture(out,CLAP_EVENT_PARAM_GESTURE_END,i);
  }
}
/* parameters */
static uint32_t pcount(const clap_plugin_t *x){(void)x;return NP;}
static bool pinfo(const clap_plugin_t *x,uint32_t i,clap_param_info_t *o){
  (void)x; if(i>=NP)return false; memset(o,0,sizeof *o); o->id=i; o->flags=CLAP_PARAM_IS_AUTOMATABLE|(P[i].kind==2?CLAP_PARAM_IS_STEPPED:0);
  snprintf(o->name,sizeof o->name,"%s",P[i].name); o->min_value=P[i].min; o->max_value=P[i].max; o->default_value=P[i].def; return true;
}
static bool pget(const clap_plugin_t *x,clap_id id,double *v){ if(id>=NP)return false; *v=atomic_load(&SELF(x)->ui[id]); return true;}
static bool ptext(const clap_plugin_t *x,clap_id id,double v,char *o,uint32_t n){ if(id>=NP||!n)return false; fx_text_in((int)id,v,(int)atomic_load(&SELF(x)->ui[PROG]),o,(int)n); return true;}
static bool pparse(const clap_plugin_t *x,clap_id id,const char *s,double *v){ (void)x; return id<NP&&fx_parse((int)id,s,v);}
static void pflush(const clap_plugin_t *x,const clap_input_events_t *in,const clap_output_events_t *o){
  P_ *p=SELF(x); int n=0; take(p); drain(p,o); for(uint32_t i=0;i<in->size(in);i++)n|=event(p,in->get(in,i)); if(n)redraw(p);
}
static const clap_plugin_params_t PARAMS={pcount,pinfo,pget,ptext,pparse,pflush};
static uint32_t rcount(const clap_plugin_t *x){(void)x;return PAGES;}
static bool rget(const clap_plugin_t *x,uint32_t i,clap_remote_controls_page_t *o){
  (void)x; if(i>=PAGES)return false; memset(o,0,sizeof *o); snprintf(o->section_name,sizeof o->section_name,"SAKURA"); snprintf(o->page_name,sizeof o->page_name,"%s",PAGE[i]); o->page_id=i+1;
  for(int k=0;k<CLAP_REMOTE_CONTROLS_COUNT;k++)o->param_ids[k]=(clap_id)ORDER[i][k]; return true; /* the last two are on SHIFT */
}
static const clap_plugin_remote_controls_t REMOTE={rcount,rget};
static uint32_t acount(const clap_plugin_t *x,bool in){(void)x;(void)in;return 1;}
static bool aget(const clap_plugin_t *x,uint32_t i,bool in,clap_audio_port_info_t *o){
  (void)x; if(i)return false; memset(o,0,sizeof *o); snprintf(o->name,sizeof o->name,in?"Input":"Output");
  o->flags=CLAP_AUDIO_PORT_IS_MAIN; o->channel_count=2; o->port_type=CLAP_PORT_STEREO; o->in_place_pair=CLAP_INVALID_ID; return true;
}
static const clap_plugin_audio_ports_t PORTS={acount,aget};
/* state: all settings */
static bool ssave(const clap_plugin_t *x,const clap_ostream_t *s){
  double v[NP]; for(int i=0;i<NP;i++)v[i]=atomic_load(&SELF(x)->ui[i]); const char *b=(const char*)v; size_t left=sizeof v;
  while(left){int64_t n=s->write(s,b,left); if(n<=0)return false; b+=n; left-=(size_t)n;} return true;
}
static bool sload(const clap_plugin_t *x,const clap_istream_t *s){
  double v[NP]; char *b=(char*)v; size_t left=sizeof v; P_ *p=SELF(x);
  while(left){int64_t n=s->read(s,b,left); if(n<=0)return false; b+=n; left-=(size_t)n;}
  for(int i=0;i<NP;i++)if(!isfinite(v[i]))return false;
  for(int i=0;i<NP;i++)atomic_store(&p->ui[i],fit(i,v[i])); atomic_store(&p->load,1); redraw(p); return true;
}
static const clap_plugin_state_t STATE={ssave,sload};
static uint32_t lat(const clap_plugin_t *x){return (uint32_t)fx_latency(&SELF(x)->f);}
static const clap_plugin_latency_t LAT={lat};
/* An endless tail: DriftOS stops running an effect whose track has gone silent, and a stopped effect never hears about
   the encoders. This keeps it running so the controls work with the music stopped; process() does next to nothing then. */
static uint32_t tail(const clap_plugin_t *x){(void)x;return UINT32_MAX;}
static const clap_plugin_tail_t TAIL={tail};
/* the touch screen */
static void edit(P_ *p,int id,double v,unsigned what){
  if(what&G_VALUE)atomic_store(&p->ui[id],fit(id,v));
  atomic_fetch_or(&p->todo[id],what); if(p->hp)p->hp->request_flush(p->host);
}
static void click(P_ *p,int id,double v){edit(p,id,v,G_BEGIN|G_VALUE|G_END);}
static void release(P_ *p){ int i=p->s.drag; p->s.drag=-1; if(i==PAD){edit(p,DAMP,0,G_END);edit(p,DECAY,0,G_END);p->s.redo=1;return;} if(i>=0&&p->s.moved){p->s.redo=1; edit(p,i,0,G_END);} }
static long now_ms(void){struct timeval t; gettimeofday(&t,NULL); return (long)((unsigned long)t.tv_sec*1000u+(unsigned long)t.tv_usec/1000u);}
static void turn_page(P_ *p,int g){ if(g!=p->s.page){p->s.page=g; p->s.redo=1; if(p->hr)p->hr->suggest_page(p->host,(clap_id)g+1);} }
static void pad(P_ *p,int x,int y){ /* the picture: left and right for the damping, up and down for the decay */
  double a=(x-GX0-12)/(double)(GW-24),b=(GY+GH-12-y)/(double)(GH-24); edit(p,DAMP,a,G_VALUE); edit(p,DECAY,b,G_VALUE);
}
static bool s_size(const void *x,uint16_t *w,uint16_t *h){(void)x;*w=SW;*h=SH;return true;}
static void s_open(const void *x,uint16_t w,uint16_t h){(void)w;(void)h; P_ *p=SELF((const clap_plugin_t*)x); p->s.drag=-1; p->s.tap_id=-1;  atomic_store(&p->want,0); if(p->hr)p->hr->suggest_page(p->host,(clap_id)p->s.page+1); atomic_store(&p->open,1);}
static void s_close(const void *x){P_ *p=SELF((const clap_plugin_t*)x); release(p); atomic_store(&p->open,0);}
static uint32_t s_render(const void *x,const sixteen_screen_surface_t *s,bool full,sixteen_screen_rect_t *d,uint32_t max){
  P_ *p=SELF((const clap_plugin_t*)x); scr_t *u=&p->s; uint32_t n=0; int over=0,moving=0; uint32_t dt=s->now_ms-u->last; if(full||dt>200)dt=33;
  cv_t c={s->pixels,s->stride,0,0,s->width<SW?s->width:SW,s->height<SH?s->height:SH}; double v[NP]; for(int i=0;i<NP;i++)v[i]=atomic_load(&p->ui[i]);
  int w=atomic_exchange(&p->want,0); if(w){int on=0,g=-1; for(int k=0;k<8;k++)if(ORDER[u->page][k]==w-1)on=1; for(int q=0;q<PAGES&&!on;q++)for(int k=0;k<6;k++)if(ORDER[q][k]==w-1)g=q; if(g>=0)turn_page(p,g);}
  if(full){for(int y=0;y<s->height;y++)for(int i=0;i<s->width;i++)s->pixels[y*s->stride+i]=0xff000000u|BG;}
  #define DIRTY(X,Y,W,H) do{ if(n<max)d[n++]=(sixteen_screen_rect_t){(int16_t)(X),(int16_t)(Y),(uint16_t)(W),(uint16_t)(H)}; else over=1; }while(0)
  int cells=full||u->redo,pic=cells||v[DAMP]!=u->shown[DAMP]||v[DECAY]!=u->shown[DECAY]; u->redo=0; if(cells){draw_top(&c,u->page); DIRTY(0,0,SW,GY);}
  if(full||dt>=28){ /* the history moves on one column a frame */
    u->last=s->now_ms; int a=height(atomic_exchange(&p->live[0],0.f)),b=height(atomic_exchange(&p->live[1],0.f)); if(a||b)u->busy=HN+1;
    if(u->busy){ memmove(u->in,u->in+1,sizeof u->in-1); memmove(u->rv,u->rv+1,sizeof u->rv-1); u->in[HN-1]=(unsigned char)a; u->rv[HN-1]=(unsigned char)b; u->busy--; pic=1; }
  }
  moving=u->busy>0; if(pic){draw_history(&c,u,v,u->drag==PAD); DIRTY(GX0,GY,GW,GH);}
  for(int i=0;i<6;i++){int id=ORDER[u->page][i]; if(cells||v[id]!=u->shown[id]||(id==GRAIN&&v[PROG]!=u->shown[PROG])){draw_cell(&c,i,id,v,u->drag==id&&u->moved); DIRTY(i*CW,CY,CW,SH-CY);}}
  memcpy(u->shown,v,sizeof v);
  #undef DIRTY
  if(moving&&p->hs)p->hs->request_redraw(p->host);
  if(full||over){d[0]=(sixteen_screen_rect_t){0,0,s->width,s->height}; return 1;}
  return n;
}
static bool s_touch(const void *x,int32_t phase,int32_t tx,int32_t ty){
  P_ *p=SELF((const clap_plugin_t*)x); scr_t *u=&p->s;
  if(phase==SIXTEEN_TOUCH_DOWN){
    release(p); if(tx<0||tx>=SW||ty<0||ty>=SH)return false; u->moved=0; u->ty=ty;
    if(ty<GY){
      if(tx>=TABX&&tx<TABX+PAGES*TABW){turn_page(p,(tx-TABX)/TABW); return true;}
      return false;
    }
    if(ty<CY){ if(tx<GX0||tx>=GX0+GW)return false; u->drag=PAD; edit(p,DAMP,0,G_BEGIN); edit(p,DECAY,0,G_BEGIN); pad(p,tx,ty); return true; }
    int id=ORDER[u->page][tx/CW]; if(id==PROG){if(ty>=CY+78){int k=(int)atomic_load(&p->ui[PROG]); click(p,PROG,tx%CW<CW/2?(k+NPR-1)%NPR:(k+1)%NPR);} return true;}
    if(id==GRAIN&&atomic_load(&p->ui[PROG])>=DUSK)return true;
    if(P[id].kind==2){click(p,id,((int)atomic_load(&p->ui[id])+1)%((int)P[id].max+1)); return true;}
    long t=now_ms(); if(u->tap_id==id&&t-u->tap_ms>=0&&t-u->tap_ms<350){u->tap_id=-1; click(p,id,P[id].def); return true;}
    u->tap_id=id; u->tap_ms=t; u->drag=id; u->val=atomic_load(&p->ui[id]); return true;
  }
  if(u->drag<0)return false; int id=u->drag;
  if(phase==SIXTEEN_TOUCH_MOVE){
    if(id==PAD){pad(p,tx,ty); return true;}
    int dy=u->ty-ty; if(!u->moved){if(dy>-6&&dy<6)return true; u->moved=1;u->tap_id=-1;u->ty=ty;u->redo=1;edit(p,id,0,G_BEGIN);return true;} /* a tap that wobbles is not a drag */
    u->ty=ty; u->val+=dy*(P[id].max-P[id].min)/220; if(u->val<P[id].min)u->val=P[id].min; if(u->val>P[id].max)u->val=P[id].max;
    double q=u->val; if(P[id].kind==1&&fabs(q)<(P[id].max-P[id].min)*.012)q=0; edit(p,id,q,G_VALUE); return true; /* the centre catches */
  }
  release(p); return true;
}
static bool s_turn(const void *x,int32_t d){(void)x;(void)d;return false;}
static bool s_push(const void *x){(void)x;return false;}
static const sixteen_plugin_screen_t SCREEN={sizeof SCREEN,SIXTEEN_SCREEN_VERSION,s_size,s_open,s_close,s_render,s_touch,s_turn,s_push};
/* lifetime and audio */
static bool init(const clap_plugin_t *x){
  P_ *p=SELF(x); fx_init(&p->f); for(int i=0;i<NP;i++)atomic_store(&p->ui[i],p->f.v[i]); p->sr=44100; p->s.drag=p->s.tap_id=-1; 
  p->hp=p->host->get_extension(p->host,CLAP_EXT_PARAMS); p->hs=p->host->get_extension(p->host,SIXTEEN_EXT_SCREEN_HOST); p->hr=p->host->get_extension(p->host,CLAP_EXT_REMOTE_CONTROLS);
  if(p->hr&&!p->hr->suggest_page)p->hr=NULL;
  if(p->hs&&(p->hs->struct_size<sizeof *p->hs||!p->hs->request_redraw))p->hs=NULL; return true;
}
static void destroy(const clap_plugin_t *x){fx_free(&SELF(x)->f); free(SELF(x));}
static bool activate(const clap_plugin_t *x,double sr,uint32_t a,uint32_t b){(void)a;(void)b; P_ *p=SELF(x); if(!(sr>=8000&&sr<=192000))return false; p->sr=sr; take(p); fx_rate(&p->f,sr); p->still=0;
  if(p->host->request_process)p->host->request_process(p->host); /* start now, even on a track that has not made a sound yet */
  return true;}
static void v0(const clap_plugin_t *x){(void)x;}
static bool start(const clap_plugin_t *x){(void)x;return true;}
static void reset(const clap_plugin_t *x){P_ *p=SELF(x); fx_clear(&p->f);}
static clap_process_status process(const clap_plugin_t *x,const clap_process_t *pr){
  P_ *p=SELF(x); uint32_t ne=pr->in_events?pr->in_events->size(pr->in_events):0,e=0,f=0,N=pr->frames_count; int ch=0;
  if(pr->audio_inputs_count<1||pr->audio_outputs_count<1||pr->audio_outputs[0].channel_count<2||pr->audio_inputs[0].channel_count<2)return CLAP_PROCESS_ERROR;
  take(p); drain(p,pr->out_events);
  float **in=pr->audio_inputs[0].data32,**out=pr->audio_outputs[0].data32;
  int quiet=1; for(uint32_t i=0;i<N;i++)if(in[0][i]!=0||in[1][i]!=0){quiet=0;break;}
  p->still=quiet?(p->still<1u<<30?p->still+N:p->still):0;
  int rest=p->still>4096&&fx_settled(&p->f); /* silent and rung out: skip the sound engine, keep taking control changes */
  if(rest){memset(out[0],0,N*sizeof(float));memset(out[1],0,N*sizeof(float));}
  while(f<N){
    uint32_t end=N;
    while(e<ne){const clap_event_header_t *h=pr->in_events->get(pr->in_events,e);
      if(h->time>f){ if(h->time<N)end=h->time; break;} ch|=event(p,h); e++;}
    if(!rest)fx_process(&p->f,in,out,(int)f,(int)end); f=end;
  }
  while(e<ne)ch|=event(p,pr->in_events->get(pr->in_events,e++));
  pr->audio_outputs[0].constant_mask=0;
  if(atomic_load_explicit(&p->open,memory_order_relaxed)){
    float a=p->f.lev_in,b=p->f.lev_wet; if(a>atomic_load_explicit(&p->live[0],memory_order_relaxed))atomic_store_explicit(&p->live[0],a,memory_order_relaxed); if(b>atomic_load_explicit(&p->live[1],memory_order_relaxed))atomic_store_explicit(&p->live[1],b,memory_order_relaxed);
    p->since+=N; if(ch||(p->since>1400&&(a>1e-3f||b>1e-3f))){p->since=0; redraw(p);}
  }
  p->f.lev_in=0; p->f.lev_wet=0;
  return CLAP_PROCESS_TAIL;
}
static const void *ext(const clap_plugin_t *x,const char *id){
  (void)x;
  if(!strcmp(id,CLAP_EXT_PARAMS))return &PARAMS;
  if(!strcmp(id,CLAP_EXT_REMOTE_CONTROLS))return &REMOTE;
  if(!strcmp(id,CLAP_EXT_LATENCY))return &LAT;
  if(!strcmp(id,CLAP_EXT_TAIL))return &TAIL;
  if(!strcmp(id,CLAP_EXT_AUDIO_PORTS))return &PORTS;
  if(!strcmp(id,CLAP_EXT_STATE))return &STATE;
  if(!strcmp(id,SIXTEEN_EXT_SCREEN))return &SCREEN;
  return NULL;
}
#define PLUGIN_ID "vcloak.sakura"
static const char *const FEAT[]={CLAP_PLUGIN_FEATURE_AUDIO_EFFECT,CLAP_PLUGIN_FEATURE_REVERB,CLAP_PLUGIN_FEATURE_STEREO,NULL};
static const clap_plugin_descriptor_t DESC={CLAP_VERSION_INIT,PLUGIN_ID,"SAKURA","vcloak","https://github.com/notadvlpr/echo-of-saturn","","","1.1.2","Reverb, echo and chorus after the Saturn's effects chip",FEAT};
static uint32_t fcount(const clap_plugin_factory_t *f){(void)f;return 1;}
static const clap_plugin_descriptor_t *fdesc(const clap_plugin_factory_t *f,uint32_t i){(void)f;return i?NULL:&DESC;}
static const clap_plugin_t *create(const clap_plugin_factory_t *f,const clap_host_t *h,const char *id){
  (void)f; if(strcmp(id,DESC.id))return NULL; P_ *p=calloc(1,sizeof *p); if(!p)return NULL; p->host=h;
  p->plugin=(clap_plugin_t){&DESC,p,init,destroy,activate,v0,start,v0,reset,process,ext,v0}; return &p->plugin;
}
static const clap_plugin_factory_t FACT={fcount,fdesc,create};
static bool einit(const char *p){(void)p;return true;}
static void edeinit(void){}
static const void *efact(const char *id){return strcmp(id,CLAP_PLUGIN_FACTORY_ID)?NULL:&FACT;}
CLAP_EXPORT const clap_plugin_entry_t clap_entry={CLAP_VERSION_INIT,einit,edeinit,efact};
