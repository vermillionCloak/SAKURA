#pragma once
typedef struct haze haze_t;
haze_t *haze_new(double sr); int haze_rate(haze_t *h,double sr); void haze_free(haze_t *h);
void haze_load(haze_t *h,int clear,double size); /* 0 Dusk, 1 Clear; empties the memory */
void haze_set(haze_t *h,double decay,double tone,double drift,double rate);
void haze_run(haze_t *h,float *l,float *r,int n); /* up to 64 samples, in place, reverb only */
int haze_quiet(const haze_t *h);
