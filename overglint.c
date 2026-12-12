/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lv2.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { LEFT, RIGHT, OUT_L, OUT_R, MODE, DRIVE, MIX, OUTPUT, BAND_LOW, BAND_MID, BAND_PRESENCE, BAND_AIR, TRIM_LOW, TRIM_MID, TRIM_PRESENCE, TRIM_AIR, ENABLE_LOW, ENABLE_MID, ENABLE_PRESENCE, ENABLE_AIR, H2_AMOUNT, EXCITER_AMOUNT, PORT_COUNT };
typedef struct { double b0, b1, b2, a1, a2; } Coeff;
typedef struct { double z1, z2; } State;
enum { FIR_SIZE = 16, FIR_MASK = FIR_SIZE - 1 };
typedef struct {
    State feed[4], h2[2], h3[2], h4[9];
    double samples[FIR_SIZE], odd[FIR_SIZE], even[FIR_SIZE];
    double octave_peak;
    unsigned position;
} Exciter;
typedef struct {
    State filter[3], legacy_h2[6];
    double peak[4], mean[4];
    Exciter exciter;
} Channel;
typedef struct {
    float *port[PORT_COUNT];
    Coeff filters[3], h2_hp, h2_lp, h2_return;
    Coeff h3_return, h4_feed_hp, h4_feed_lp, h4_interstage, h4_lp;
    double fir[FIR_SIZE / 2], h4_release, h3_rate_gain;
    double h2, h2_rate_gain, amount;
    int exciter_active;
    Channel channels[2];
    double meter[4], meter_decay;
    double slow, fast, decay, smoothing;
    double trim[4], drive, mix, output, enabled[4];
    int fresh;
} Plugin;

static Coeff filter_coeff(double rate, double hz, int high) {
    double k = tan(3.141592653589793 * fmin(hz/rate, 0.45));
    double norm = 1.0 / (1.0 + sqrt(2.0)*k + k*k);
    double b = (high ? 1.0 : k*k)*norm;
    return (Coeff){b, (high ? -2 : 2)*b, b, 2*(k*k-1)*norm,
                   (1-sqrt(2.0)*k+k*k)*norm};
}
static double filter(Coeff c, State *s, double x) {
    double y = c.b0*x + s->z1;
    s->z1 = c.b1*x - c.a1*y + s->z2;
    s->z2 = c.b2*x - c.a2*y;
    if (fabs(s->z1)<1e-25) s->z1=0;
    if (fabs(s->z2)<1e-25) s->z2=0;
    return y;
}
static double cascade(Coeff c, State states[2], double input) {
    return filter(c, &states[1], filter(c, &states[0], input));
}

/* Symmetric, 16-tap Blackman-windowed fractional-delay filter. */
static void design_half_sample(double weights[FIR_SIZE / 2]) {
    const double pi = 3.141592653589793;
    double sum = 0;
    for (unsigned i = 0; i < FIR_SIZE / 2; ++i) {
        double t = i - 7.5;
        double window = .42 - .5*cos(2*pi*i/15) + .08*cos(4*pi*i/15);
        weights[i] = sin(pi*t)/(pi*t) * window;
        sum += 2 * weights[i];
    }
    for (unsigned i = 0; i < FIR_SIZE / 2; ++i)
        weights[i] /= sum;
}

static double half_sample(const Plugin *p, const double history[FIR_SIZE], unsigned pos) {
    double sum = 0;
    for (unsigned i = 0; i < FIR_SIZE / 2; ++i)
        sum += p->fir[i] * (history[(pos-i) & FIR_MASK] + history[(pos+1+i) & FIR_MASK]);
    return sum;
}

static double third_harmonic(const Plugin *p, Exciter *e, double feed) {
    unsigned pos = e->position;
    e->samples[pos] = feed;
    double half = half_sample(p, e->samples, pos);
    double whole = e->samples[(pos-7) & FIR_MASK];
    e->odd[pos] = half * half * half;
    e->even[pos] = whole * whole * whole;
    double down = .5 * (e->even[(pos-8) & FIR_MASK] + half_sample(p, e->odd, pos));
    e->position = (pos+1) & FIR_MASK;
    return cascade(p->h3_return, e->h3, down);
}

static double harmonics(const Plugin *p, Exciter *e, double presence, double input) {
    double feed = cascade(p->h2_hp, e->feed, presence);
    feed = cascade(p->h2_lp, e->feed+2, feed);
    double h2 = cascade(p->h2_return, e->h2, 2*feed*feed);

    double low = cascade(p->h4_feed_hp, e->h4, input);
    low = cascade(p->h4_feed_lp, e->h4+2, low);
    double octave = cascade(p->h4_interstage, e->h4+4, 2*low*low);
    e->octave_peak = fmax(fabs(octave), e->octave_peak*p->h4_release);
    if (e->octave_peak < 1e-20) e->octave_peak = 0;
    double h4 = cascade(p->h2_return, e->h4+6, 2*octave*octave/fmax(.001, e->octave_peak));
    h4 = filter(p->h4_lp, e->h4+8, h4);

    double h3 = p->h3_rate_gain > 0 ? third_harmonic(p, e, feed) : 0;
    return h2 + 11.48806*p->h3_rate_gain*h3 + .50647*h4;
}

/* Some hosts feed a non-finite value while reconnecting. Inspect the IEEE
   float exponent even when the wrapper is built with finite-math assumptions. */
static float finite_input(float value, float fallback) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return (bits & 0x7f800000u) == 0x7f800000u ? fallback : value;
}

static double control(Plugin *p, int i, double lo, double hi, float fallback) {
    float v = p->port[i] ? finite_input(*p->port[i], fallback) : fallback;
    return fmin(hi, fmax(lo, v));
}
static LV2_Handle instantiate(const LV2_Descriptor *d, double rate, const char *path,
                              const LV2_Feature *const *features) {
    (void)d; (void)path; (void)features;
    if (!(rate>0) || !isfinite(rate)) return NULL;
    Plugin *p=calloc(1,sizeof(*p));
    if (!p) return NULL;
    p->filters[0]=filter_coeff(rate,80,0);
    p->filters[1]=filter_coeff(rate,3000,1);
    p->filters[2]=filter_coeff(rate,9000,1);
    p->h2_hp=filter_coeff(rate,4000,1);
    p->h2_lp=filter_coeff(rate,7000,0);
    p->h2_return=filter_coeff(rate,8000,1);
    /* Fade out the branch at rates that cannot carry its upper octave. */
    p->h2_rate_gain=fmin(1,fmax(0,(rate-28000)/4000));
    p->h3_return = filter_coeff(rate, 12000, 1);
    p->h3_rate_gain = fmin(1, fmax(0, (rate-32000)/12100));
    p->h4_feed_hp = filter_coeff(rate, 2000, 1);
    p->h4_feed_lp = filter_coeff(rate, 3000, 0);
    p->h4_interstage = filter_coeff(rate, 4000, 1);
    p->h4_lp = filter_coeff(rate, 12000, 0);
    p->h4_release = exp(-1/(rate*.030));
    design_half_sample(p->fir);
    p->slow=-expm1(-1/(rate*.100));
    p->fast=-expm1(-1/(rate*.0005));
    p->decay=exp(-1/(rate*.008));
    p->meter_decay=exp(-1/(rate*.22));
    p->smoothing=-expm1(-1/(rate*.008));
    p->fresh=1;
    return p;
}
static void connect_port(LV2_Handle h,uint32_t port,void *data) {
    if (port<PORT_COUNT) ((Plugin*)h)->port[port]=data;
}
static void activate(LV2_Handle h) {
    Plugin *p=h;
    p->exciter_active = 0;
    memset(p->meter,0,sizeof(p->meter));
    memset(p->channels,0,sizeof(p->channels)); p->fresh=1;
}
static double process(Plugin *p, Channel *c, double x) {
    double low=filter(p->filters[0],&c->filter[0],x);
    double high=filter(p->filters[1],&c->filter[1],x);
    double air=filter(p->filters[2],&c->filter[2],x);
    double band[4]={low,x-low-high,high,air};
    double extra=0, presence=high;
    for (int i=0;i<4;i++) {
        const double knee=.01; /* -40 dB relative to internal peak reference */
        double v=band[i]*p->drive*p->trim[i];
        double level=fabs(v);
        c->peak[i]=fmax(level,c->peak[i]*p->decay);
        double target=.75*c->peak[i]+.25*level;
        double difference=target-c->mean[i];
        double speed=fmin(1.0,fabs(difference)/(4*knee+c->mean[i]));
        double alpha=p->slow+(p->fast-p->slow)*speed*speed;
        c->mean[i]+=alpha*difference;
        if(c->mean[i]<1e-20) c->mean[i]=0;
        if(c->peak[i]<1e-20) c->peak[i]=0;
        double ratio=c->mean[i]/knee;
        double gain=(i==3 ? 2.85 : 2.16227766)/sqrt(1+ratio*ratio);
        /* Symmetric transient limiting applies only to the differential path. */
        double correction=fmin(.065,fmax(-.065,v*gain));
        double branch=p->enabled[i]*correction/p->trim[i];
        extra+=branch;
        if (i == 2) presence += branch/p->drive;
        if(p->port[BAND_LOW+i])
            p->meter[i]=fmax(p->meter[i],fabs(branch*p->mix*p->output/p->drive));
    }
    double wet=extra/p->drive;
    if (p->h2 > 1e-10) {
        double feed = cascade(p->h2_hp, c->legacy_h2, x);
        feed = cascade(p->h2_lp, c->legacy_h2+2, feed);
        wet += p->h2*cascade(p->h2_return, c->legacy_h2+4, 2*feed*feed);
    }
    if (p->exciter_active)
        wet += p->amount * harmonics(p, &c->exciter, presence, x);
    return p->output*(x+p->mix*wet);
}
/* Stop zero-target ramps before they reach subnormal floating-point values. */
static double ramp(double current, double target, double alpha) {
    double value = current + alpha*(target-current);
    return target == 0 && value < 1e-12 ? 0 : value;
}

static void run(LV2_Handle h,uint32_t frames) {
    Plugin *p=h;
    double drive=pow(10,control(p,DRIVE,-18,18,0)/20);
    double output=pow(10,control(p,OUTPUT,-24,12,0)/20);
    double mix=control(p,MIX,0,100,100)/100;
    double h2=control(p,H2_AMOUNT,0,100,0)*.01*p->h2_rate_gain;
    double fraction = .0075 * control(p,EXCITER_AMOUNT,0,100,0);
    double amount = 8*fraction*exp2(8*fmax(0,fraction-.5))*p->h2_rate_gain;
    int full=control(p,MODE,0,1,1)<.5;
    double enabled[4];
    for(int i=0;i<4;i++) {
        double choice=control(p,ENABLE_LOW+i,-1,1,-1);
        enabled[i]=choice<-.5 ? (full || i>=2) : choice>=.5;
    }
    double trim[4];
    for(int i=0;i<4;i++) trim[i]=pow(10,-control(p,TRIM_LOW+i,-18,18,0)/20);
    if(p->fresh) {
        memcpy(p->trim,trim,sizeof trim);
        p->amount=amount; p->h2=h2; p->drive=drive; p->output=output; p->mix=mix; memcpy(p->enabled,enabled,sizeof enabled); p->fresh=0;
    }
    for(uint32_t n=0;n<frames;n++) {
        for(int i=0;i<4;i++) p->trim[i]+=p->smoothing*(trim[i]-p->trim[i]);
        double previous_h2 = p->h2;
        p->h2=ramp(p->h2,h2,p->smoothing);
        if (p->h2 <= 1e-10 && previous_h2 > 1e-10) {
            for (int ch=0; ch<2; ++ch)
                memset(p->channels[ch].legacy_h2, 0, sizeof p->channels[ch].legacy_h2);
        }
        p->amount = ramp(p->amount,amount,p->smoothing);
        if (p->amount <= 1e-10 && p->exciter_active) {
            for (int ch=0; ch<2; ++ch)
                memset(&p->channels[ch].exciter, 0, sizeof(Exciter));
        }
        p->exciter_active = p->amount > 1e-10;
        p->drive+=p->smoothing*(drive-p->drive);
        p->output+=p->smoothing*(output-p->output);
        p->mix=ramp(p->mix,mix,p->smoothing);
        for(int i=0;i<4;i++) p->enabled[i]=ramp(p->enabled[i],enabled[i],p->smoothing);
        for (int i=0;i<4;i++) p->meter[i]=p->meter[i]<1e-12 ? 0 : p->meter[i]*p->meter_decay;
        double l=finite_input(p->port[LEFT][n], 0), r=finite_input(p->port[RIGHT][n], 0);
        p->port[OUT_L][n]=(float)process(p,&p->channels[0],l);
        p->port[OUT_R][n]=(float)process(p,&p->channels[1],r);
    }
    for(int i=0;i<4;i++) if(p->port[BAND_LOW+i])
        *p->port[BAND_LOW+i]=(float)(20*log10(fmax(0.000251188643,fmin(1,p->meter[i]))));
}
static const LV2_Descriptor descriptor={"urn:plugarikehitys:a-stretch",instantiate,
    connect_port,activate,run,NULL,free,NULL};
LV2_SYMBOL_EXPORT const LV2_Descriptor *lv2_descriptor(uint32_t i) {
    return i ? NULL : &descriptor;
}
