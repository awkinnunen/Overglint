/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lv2.h"
#include "dsp_sample.h"
#define METER_URI "urn:plugarikehitys:a-stretch#meterFrame"
#define METER_COUNT 8
#define METER_PERIOD_MS 40
#include "meter_feed.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { LEFT, RIGHT, OUT_L, OUT_R, MODE, DRIVE, MIX, OUTPUT, BAND_LOW, BAND_MID, BAND_PRESENCE, BAND_AIR, TRIM_LOW, TRIM_MID, TRIM_PRESENCE, TRIM_AIR, ENABLE_LOW, ENABLE_MID, ENABLE_PRESENCE, ENABLE_AIR, H2_AMOUNT, EXCITER_AMOUNT,
    DYNO_AMOUNT, DYNO_MASTER, DYNO_ROUTE, DYNO_LOW, DYNO_MID, DYNO_PRESENCE, DYNO_AIR,
    DYNO_ON_LOW, DYNO_ON_MID, DYNO_ON_PRESENCE, DYNO_ON_AIR, DYNO_METER_LOW, DYNO_METER_MID, DYNO_METER_PRESENCE, DYNO_METER_AIR, PORT_COUNT };
typedef struct { double b0, b1, feedback1, feedback2; } Coeff;
typedef struct { Sample z1, z2; } State;
/* The block size only bounds scratch space. No audio is queued between
   run() calls. The leading samples of each FIR are shared with the last block. */
enum { BLOCK_SIZE = 64, FIR_SIZE = 16, HISTORY = FIR_SIZE-1, EVEN_DELAY = 7 };
enum { GROUPS = OVERGLINT_STEREO ? 1 : 2 };
typedef struct {
    Sample samples[HISTORY + BLOCK_SIZE], odd[HISTORY + BLOCK_SIZE];
} Interpolator;
typedef struct {
    State feed[4], h2[2], h3[2], h4[9];
    Interpolator fir;
    Sample octave_peak;
} Exciter;
typedef struct {
    Sample energy, correlation, peak;
    int valid;
} DynoState;
typedef struct {
    Interpolator fir;
    Sample even[EVEN_DELAY + BLOCK_SIZE];
} DynoFIR;
typedef struct {
    State filter[3], legacy_h2[6];
    Sample peak[4], mean[4];
    DynoState shape[4];
    DynoFIR high[2];
    Exciter exciter;
    int h2_active, exciter_active;
    double meter[8];
} ChannelGroup;
typedef struct {
    double trim[4], drive, mix, output, enabled[4], h2, amount;
    double dyno, threshold[4], on[4];
} Controls;
typedef struct {
    Controls ctl;
    double inv_drive, inv_trim[4];
} Frame;
typedef struct {
    Sample input[GROUPS][BLOCK_SIZE], band[4][BLOCK_SIZE];
    Sample boost[BLOCK_SIZE], color[BLOCK_SIZE], feed[BLOCK_SIZE];
    Sample delta[BLOCK_SIZE], tmp[BLOCK_SIZE], branch[BLOCK_SIZE];
} Block;
typedef struct {
    float *port[PORT_COUNT];
    Coeff filters[3], h2_hp, h2_lp, h2_return;
    Coeff h3_return, h4_feed_hp, h4_feed_lp, h4_interstage, h4_lp;
    double fir[FIR_SIZE / 2], h4_release, h3_rate_gain;
    double h2_rate_gain;
    ChannelGroup channels[GROUPS];
    double meter_decay;
    double slow, fast, decay, smoothing, projection, release;
    Controls current;
    int fresh, route;
    /* Constant controls share frame zero. During automation each sample
       has its own smoothed values, shared across bands and channels. */
    unsigned stride;
    Controls cached_target;
    uint32_t control_bits[DYNO_METER_LOW];
    Frame params[BLOCK_SIZE];
    Block work;
    MeterFeed panel;
} Plugin;

static inline const Frame *frame(const Plugin *p, unsigned n) {
    return p->params + n*p->stride;
}

/* Isolate register-heavy kernels on the Dwarf's Cortex-A35. */
#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
#define DSP_KERNEL __attribute__((noinline))
#else
#define DSP_KERNEL
#endif

/* The compressor denominator is always >= 1. On AArch64 use a double
   reciprocal square root with three Newton refinements. Keep the original
   division on targets without the paired FP64 instructions. */
static inline Sample comp_gain(double scale, Sample denominator) {
#if OVERGLINT_STEREO && defined(__aarch64__) && defined(__ARM_NEON)
    Sample y = vrsqrteq_f64(denominator);
    for (int step=0; step<3; ++step)
        y *= vrsqrtsq_f64(y,denominator*y);
    return scale*y;
#else
    return scale/root(denominator);
#endif
}

static Coeff filter_coeff(double rate, double hz, int high) {
    double k = tan(3.141592653589793 * fmin(hz/rate, 0.45));
    double norm = 1.0 / (1.0 + sqrt(2.0)*k + k*k);
    double b = (high ? 1.0 : k*k)*norm;
    /* Store signed feedback coefficients so the inner loop only adds. */
    return (Coeff){b, (high ? -2 : 2)*b, 2*(1-k*k)*norm,
                   -(1-sqrt(2.0)*k+k*k)*norm};
}
static inline Sample filter(Coeff c, State *s, Sample x) {
    /* All the Butterworth sections here have b2 == b0. */
    Sample y = c.b0*x + s->z1;
    s->z1 = flush_small(c.b1*x + c.feedback1*y + s->z2, 1e-25);
    s->z2 = flush_small(c.b0*x + c.feedback2*y, 1e-25);
    return y;
}
static inline Sample cascade(Coeff c, State states[2], Sample input) {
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

/* Each output uses the same symmetric pairs in the same summation order
   as the single-sample filter. Move the overlap just once per block. */
static DSP_KERNEL void interpolate(const Plugin *p, const Sample *restrict in,
                                   Sample *restrict result, unsigned count) {
#if defined(__clang__) && defined(__aarch64__)
#pragma clang loop unroll_count(2)
#endif
    for (unsigned n=0; n<count; ++n) {
        const Sample *x = in+n;
        Sample sum = both(0);
        for (unsigned i=0; i<FIR_SIZE/2; ++i)
            sum += p->fir[i]*(x[HISTORY-i]+x[i]);
        result[n] = sum;
    }
}

static void preserve_history(Interpolator *f, unsigned count) {
    memmove(f->samples, f->samples+count, HISTORY*sizeof(Sample));
    memmove(f->odd, f->odd+count, HISTORY*sizeof(Sample));
}

/* Both halves of the exciter band-pass stay in registers. Start the
   next high-pass pair before advancing the low-pass pair, then drain the
   final value inside this same block. No lookahead and no extra buffer. */
static DSP_KERNEL void band_block(Coeff hp, Coeff lp, State states[4],
                                   const Sample *src, Sample *dst, unsigned count) {
    State a=states[0], b=states[1], c=states[2], d=states[3];
    Sample x=filter(hp,&b,filter(hp,&a,src[0]));
    for(unsigned n=1;n<count;++n) {
        const Sample next=filter(hp,&b,filter(hp,&a,src[n]));
        dst[n-1]=filter(lp,&d,filter(lp,&c,x));
        x=next;
    }
    dst[count-1]=filter(lp,&d,filter(lp,&c,x));
    states[0]=a;states[1]=b;states[2]=c;states[3]=d;
}

static DSP_KERNEL void harmonics(const Plugin *p, Exciter *e, Sample *feed,
                                 const Sample *input, Sample *wet, unsigned count) {
    Sample *x = e->fir.samples, *odd = e->fir.odd;
    band_block(p->h2_hp, p->h2_lp, e->feed, feed, x+HISTORY, count);
    Sample up[BLOCK_SIZE], down[BLOCK_SIZE];
    if (p->h3_rate_gain > 0) {
        interpolate(p, x, up, count);
        for (unsigned n=0; n<count; ++n)
            odd[n+HISTORY] = up[n]*up[n]*up[n];
        interpolate(p, odd, down, count);
    }
    for (unsigned n=0; n<count; ++n) {
        Sample t = x[n+HISTORY];
        Sample h2 = cascade(p->h2_return, e->h2, 2.0*t*t);
        Sample h3 = both(0);
        if (p->h3_rate_gain > 0) {
            /* The integer phase has a 7 + 8 sample delay. */
            Sample whole = x[n];
            h3 = cascade(p->h3_return, e->h3, .5*(whole*whole*whole+down[n]));
        }
        feed[n] = h2 + 11.48806*p->h3_rate_gain*h3;
    }
    /* The interpolation buffers are now free for the fourth harmonic. */
    band_block(p->h4_feed_hp, p->h4_feed_lp, e->h4, input, up, count);
    for (unsigned n=0; n<count; ++n) {
        Sample low = up[n];
        Sample octave = cascade(p->h4_interstage, e->h4+4, 2.0*low*low);
        e->octave_peak = flush_small(larger(magnitude(octave), e->octave_peak*p->h4_release), 1e-20);
        down[n] = 2.0*octave*octave/larger(both(.001),e->octave_peak);
    }
    for (unsigned n=0; n<count; ++n) {
        Sample h4 = cascade(p->h2_return, e->h4+6, down[n]);
        h4 = filter(p->h4_lp, e->h4+8, h4);
        wet[n] += frame(p,n)->ctl.amount*(feed[n]+.50647*h4);
    }
    if (p->h3_rate_gain > 0) preserve_history(&e->fir, count);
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
    meter_init(&p->panel,rate,features);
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
    p->projection=-expm1(-1/(rate*.035));
    p->release=exp(-1/(rate*.080));
    p->fresh=1;
    return p;
}
static void connect_port(LV2_Handle h,uint32_t port,void *data) {
    Plugin *p=h;
    if (port<PORT_COUNT) p->port[port]=data;
    else if(port==PORT_COUNT)p->panel.request=data;
    else if(port==PORT_COUNT+1)p->panel.notify=data;
}
static void activate(LV2_Handle h) {
    Plugin *p=h;
    memset(p->channels,0,sizeof(p->channels)); p->fresh=1;
    meter_reset(&p->panel);
}
enum { PRE, PARALLEL, POST };

static inline double decay_meter(const Plugin *p, double meter) {
    return meter < 1e-12 ? 0 : meter*p->meter_decay;
}

/* Soft cubic saturation with adaptive gain compensation. Fit the
   linear part of the cubic to this channel's recent input, then remove
   that component from the return. For a steady sine of peak A the fit
   approaches 3*A^2/4, leaving predominantly the third harmonic. */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((always_inline))
#endif
static inline void dyno_kernel(const Plugin *p, ChannelGroup *c, int i,
                                  const Sample *restrict src, Sample *restrict delta,
                                  unsigned count, DynoFIR *f, bool metering) {
    DynoState *s = &c->shape[i];
    if (!s->valid) {
        if (f) memset(f, 0, sizeof(*f));
        s->peak = s->energy = s->correlation = both(0);
        s->valid = 1;
    }
    /* Presence and Air run at 2x. Align the two phases 1/2 sample apart,
       limiting both before decimation. Only the residual is delayed. */
    Sample up[BLOCK_SIZE], ref[BLOCK_SIZE];
    if (f) {
        memcpy(f->fir.samples+HISTORY, src, count*sizeof(Sample));
        interpolate(p, f->fir.samples, up, count);
    }
    Sample held = s->peak, en = s->energy, corr = s->correlation;
    for (unsigned n=0; n<count; ++n) {
        const Controls *ctl = &frame(p,n)->ctl;
        double amount = ctl->dyno*ctl->on[i];
        double t = ctl->threshold[i];
        Sample x = f ? f->fir.samples[n+EVEN_DELAY] : src[n];
        Sample power = x*x, moment = power*power;
        Sample limit = magnitude(x);
        Sample half = f ? up[n] : both(0);
        if (f) {
            Sample h2 = half*half;
            power = .5*(power+h2);
            moment = .5*(moment+h2*h2);
            limit = larger(limit,magnitude(half));
        }
        held = flush_small(larger(limit,held*p->release),1e-14);
        en = flush_small(en+p->projection*(power-en),1e-28);
        corr = flush_small(corr+p->projection*(moment-corr),1e-40);
        Sample peak2 = held*held;
        Sample energy = larger(en,both(1e-24));
        Sample linear = smaller(peak2*energy,corr);
        Sample gain = both(.65*amount)/(energy*(peak2+t*t));
        Sample v = gain*x*(linear-energy*x*x);
        if (f) {
            f->fir.odd[n+HISTORY] = gain*half*(linear-energy*half*half);
            f->even[n+EVEN_DELAY] = v;
        } else {
            delta[n] = v;
        }
        /* Relative colour level, with a -72 dBFS reference floor. */
        if (metering) ref[n] = larger(held,both(.000251188643));
    }
    s->peak = held;
    s->energy = en;
    s->correlation = corr;
    if (f) {
        interpolate(p, f->fir.odd, delta, count);
        for (unsigned n=0; n<count; ++n)
            delta[n] = .5*(f->even[n]+delta[n]);
        preserve_history(&f->fir, count);
        memmove(f->even, f->even+count, EVEN_DELAY*sizeof(Sample));
    }
    if (!metering) return;
    /* Both lanes use the same held maximum for the relative comparison. */
    Sample m = both(c->meter[4+i]);
    const int show = p->panel.managed || p->port[DYNO_METER_LOW+i] != NULL;
#if defined(__clang__) && defined(__aarch64__)
#pragma clang loop unroll(disable)
#endif
    for (unsigned n=0; n<count; ++n) {
        m = flush_small(m,1e-12)*p->meter_decay;
        if (show && stereo_peak(magnitude(delta[n])-ref[n]*m)>0)
            m = both(stereo_peak(magnitude(delta[n])/ref[n]));
    }
    c->meter[4+i] = stereo_peak(m);
}

static DSP_KERNEL void dyno_block(const Plugin *p, ChannelGroup *c, int i,
                                  const Sample *restrict src, Sample *restrict delta,
                                  unsigned count) {
    /* Select the 2x kernel once per band, outside the sample loop. */
    if (i>=2) {
        if (p->panel.active) dyno_kernel(p,c,i,src,delta,count,&c->high[i-2],true);
        else dyno_kernel(p,c,i,src,delta,count,&c->high[i-2],false);
    } else {
        if (p->panel.active) dyno_kernel(p,c,i,src,delta,count,NULL,true);
        else dyno_kernel(p,c,i,src,delta,count,NULL,false);
    }
}

static DSP_KERNEL void split_block(const Plugin *p, ChannelGroup *c, Block *w,
                                   const Sample *input, unsigned count) {
    State a = c->filter[0], b = c->filter[1], d = c->filter[2];
    for (unsigned n=0; n<count; ++n) {
        Sample x = input[n];
        Sample low = filter(p->filters[0], &a, x);
        Sample high = filter(p->filters[1], &b, x);
        Sample air = filter(p->filters[2], &d, x);
        w->band[0][n] = low;
        w->band[1][n] = x-low-high;
        w->band[2][n] = high;
        w->band[3][n] = air;
        w->boost[n] = w->color[n] = both(0);
    }
    c->filter[0] = a;
    c->filter[1] = b;
    c->filter[2] = d;
}

#if defined(__GNUC__) || defined(__clang__)
__attribute__((always_inline))
#endif
static inline void comp_loop(const Plugin *p, ChannelGroup *c, int i,
                                  const Sample *restrict src, Sample *restrict out, unsigned count, bool metering) {
    Sample prev = c->mean[i], pk = c->peak[i];
    /* Decay and level scaling are monotone. Track the two lanes together
       and take the stereo maximum only once per block. */
    Sample meter = both(c->meter[i]);
    const bool show = metering && (p->panel.managed || p->port[BAND_LOW+i]);
    const double knee = .01;
    const int enabled = frame(p,0)->ctl.enabled[i] != 0;
    for (unsigned n=0; n<count; ++n) {
        const Frame *f = frame(p,n);
        const Controls *ctl = &f->ctl;
        Sample v = src[n]*ctl->drive*ctl->trim[i];
        Sample level = magnitude(v);
        Sample peak = larger(level, pk*p->decay);
        Sample target = .75*peak + .25*level;
        Sample difference = target-prev;
        Sample speed = smaller(both(1), magnitude(difference)/(4*knee+prev));
        Sample alpha = p->slow+(p->fast-p->slow)*speed*speed;
        prev = flush_small(prev+alpha*difference, 1e-20);
        pk = flush_small(peak, 1e-20);
        if (metering) meter = flush_small(meter,1e-12)*p->meter_decay;
        /* Keep the detector warm while muted, including during mode changes. */
        if (!enabled) continue;
        Sample ratio = prev*(1.0/knee);
        Sample gain = comp_gain(i==3 ? 2.85 : 2.16227766, 1.0+ratio*ratio);
        Sample correction = smaller(both(.065),larger(both(-.065),v*gain));
        Sample branch = ctl->enabled[i]*correction*f->inv_trim[i];
        out[n] = branch;
        if (show) {
            Sample level_out = magnitude(branch)*ctl->mix*ctl->output*f->inv_drive;
            meter = larger(level_out,meter);
        }
    }
    c->meter[i] = stereo_peak(meter);
    c->mean[i] = prev;
    c->peak[i] = pk;
}

static DSP_KERNEL void comp_block(const Plugin *p, ChannelGroup *c, int i,
                                  const Sample *restrict src, Sample *restrict out, unsigned count) {
    if (p->panel.active) comp_loop(p,c,i,src,out,count,true);
    else comp_loop(p,c,i,src,out,count,false);
}

static void process_block(Plugin *p, int group, unsigned count) {
    ChannelGroup *c = &p->channels[group];
    Block *w = &p->work;
    Sample *input = w->input[group];
    const Controls *ctl = &frame(p,0)->ctl;
    split_block(p,c,w,input,count);
    for (int i=0; i<4; ++i) {
        int dyno = ctl->dyno*ctl->on[i] > 0;
        Sample *band = w->band[i], *src = band;
        if (!dyno) {
            c->shape[i].valid = 0;
            if (p->panel.active) for (unsigned n=0; n<count; ++n)
                c->meter[4+i] = decay_meter(p,c->meter[4+i]);
        } else if (p->route != POST) {
            dyno_block(p,c,i,band,w->delta,count);
            if (p->route == PRE) {
                for (unsigned n=0; n<count; ++n) w->tmp[n] = band[n]+w->delta[n];
                src = w->tmp;
            }
        }
        comp_block(p,c,i,src,w->branch,count);
        if (ctl->enabled[i]) {
            for (unsigned n=0; n<count; ++n) w->boost[n] += w->branch[n];
        }
        if (i==2 && ctl->amount > 1e-10) {
            if (ctl->enabled[i]) {
                for (unsigned n=0; n<count; ++n)
                    w->feed[n] = band[n]+w->branch[n]*frame(p,n)->inv_drive;
            } else {
                memcpy(w->feed, band, count*sizeof(Sample));
            }
        }
        if (dyno) {
            if (p->route == POST) {
                if (ctl->enabled[i]) {
                    for (unsigned n=0; n<count; ++n) {
                        const Frame *f = frame(p,n);
                        w->tmp[n] = band[n]+f->ctl.mix*w->branch[n]*f->inv_drive;
                    }
                    src = w->tmp;
                }
                dyno_block(p,c,i,src,w->delta,count);
            }
            for (unsigned n=0; n<count; ++n) w->color[n] += w->delta[n];
        }
    }
    for (unsigned n=0; n<count; ++n) {
        const Frame *f = frame(p,n);
        Sample wet = w->boost[n]*f->inv_drive;
        if (ctl->h2 > 1e-10) {
            Sample feed = cascade(p->h2_hp, c->legacy_h2, input[n]);
            feed = cascade(p->h2_lp, c->legacy_h2+2, feed);
            wet += f->ctl.h2*cascade(p->h2_return, c->legacy_h2+4, 2.0*feed*feed);
        }
        w->boost[n] = wet;
    }
    if (ctl->h2 <= 1e-10 && c->h2_active) memset(c->legacy_h2, 0, sizeof c->legacy_h2);
    c->h2_active = ctl->h2 > 1e-10;
    if (ctl->amount > 1e-10)
        harmonics(p,&c->exciter,w->feed,input,w->boost,count);
    else if (c->exciter_active)
        memset(&c->exciter, 0, sizeof c->exciter);
    c->exciter_active = ctl->amount > 1e-10;
    for (unsigned n=0; n<count; ++n) {
        const Controls *v = &frame(p,n)->ctl;
        input[n] = v->output*(input[n]+v->mix*w->boost[n]+w->color[n]);
    }
}

/* Stop zero-target ramps before they reach subnormal floating-point values. */
static double ramp(double current, double target, double alpha) {
    double value = current + alpha*(target-current);
    return target == 0 && value < 1e-12 ? 0 : value;
}

static Controls read_controls(Plugin *p) {
    Controls t;
    t.drive = pow(10,control(p,DRIVE,-18,18,0)/20);
    t.output = pow(10,control(p,OUTPUT,-24,12,0)/20);
    t.mix = control(p,MIX,0,100,100)/100;
    t.h2 = control(p,H2_AMOUNT,0,100,0)*.01*p->h2_rate_gain;
    /* Dial 10 reaches the former 110% maximum. The last division
       increases only the exciter return by another ten percent. */
    double percent = control(p,EXCITER_AMOUNT,0,120,0);
    double exciter = fmin(110,percent);
    double fraction = .0075 * fmin(100,exciter);
    t.amount = 8*fraction*exp2(8*fmax(0,fraction-.5))*p->h2_rate_gain;
    t.amount *= 1 + .02*fmax(0,exciter-100);
    t.amount *= 1 + .01*fmax(0,percent-110);
    t.dyno = .01*control(p,DYNO_AMOUNT,0,100,0);
    double master = control(p,DYNO_MASTER,-60,0,-24);
    int full = control(p,MODE,0,1,1)<.5;
    for(int i=0; i<4; i++) {
        static const double sensitivity[] = {6,0,18,30};
        double offset = control(p,DYNO_LOW+i,-24,i==1?36:24,0);
        t.threshold[i] = pow(10,(master+offset-sensitivity[i])/20);
        t.on[i] = control(p,DYNO_ON_LOW+i,0,1,1) >= .5;
        double choice = control(p,ENABLE_LOW+i,-1,1,-1);
        t.enabled[i] = choice<-.5 ? (full || i>=2) : choice>=.5;
        t.trim[i] = pow(10,-control(p,TRIM_LOW+i,-18,18,0)/20);
    }
    return t;
}

static void prepare(Frame *f, const Controls *ctl) {
    f->ctl = *ctl;
    f->inv_drive = 1.0/ctl->drive;
    for (int i=0; i<4; ++i) f->inv_trim[i] = 1.0/ctl->trim[i];
}

static void smooth(Plugin *p, const Controls *target) {
    Controls *c = &p->current;
    double a = p->smoothing;
    c->dyno = ramp(c->dyno,target->dyno,a);
    c->h2 = ramp(c->h2, target->h2, a);
    c->amount = ramp(c->amount, target->amount, a);
    c->drive += a*(target->drive-c->drive);
    c->output += a*(target->output-c->output);
    c->mix = ramp(c->mix, target->mix, a);
    for (int i=0; i<4; ++i) {
        c->threshold[i] += a*(target->threshold[i]-c->threshold[i]);
        c->on[i] = ramp(c->on[i],target->on[i],a);
        c->trim[i] += a*(target->trim[i]-c->trim[i]);
        c->enabled[i] = ramp(c->enabled[i], target->enabled[i], a);
    }
}

/* Keep branch decisions constant inside each block. Values still change
   sample by sample. Split exactly where an effect starts or finishes fading
   so that clearing detector and filter histories is sample-accurate. */
static unsigned active_mask(const Controls *c) {
    unsigned mask = (c->h2 > 1e-10) | ((c->amount > 1e-10) << 1);
    for (int i=0; i<4; ++i) {
        mask = (mask << 1) | (c->enabled[i] != 0);
        mask = (mask << 1) | (c->dyno*c->on[i] > 0);
    }
    return mask;
}

/* Cache the unsmoothed target only. Compare the raw input bits so a
   disconnected optional port, a NaN and a real zero are handled correctly.
   Missing controls have the same default as non-finite controls. */
static Controls target_controls(Plugin *p) {
    int changed = p->fresh;
    for (int i=MODE; i<DYNO_METER_LOW; ++i) {
        if ((i>=BAND_LOW && i<=BAND_AIR) || i==DYNO_ROUTE) continue;
        uint32_t bits = 0x7fc00000u;
        if (p->port[i]) memcpy(&bits,p->port[i],sizeof bits);
        changed |= bits != p->control_bits[i];
        p->control_bits[i] = bits;
    }
    if (changed) p->cached_target = read_controls(p);
    return p->cached_target;
}

static void run(LV2_Handle h,uint32_t frames) {
    Plugin *p = h;
    // Display activity never resets the compressor, Dyno or filter state.
    const bool was_active=p->panel.active;
    meter_begin(&p->panel,frames);
    if(was_active && !p->panel.active)
        for(int g=0;g<GROUPS;++g)memset(p->channels[g].meter,0,sizeof(p->channels[g].meter));
    Controls target = target_controls(p);
    int route = (int)(control(p,DYNO_ROUTE,0,2,PARALLEL)+.5);
    /* Fade out and back around changes in detector topology. */
    if (p->fresh || p->current.dyno < .0001) p->route = route;
    if (route != p->route) target.dyno = 0;
    if (p->fresh) {
        p->current = target;
        p->fresh = 0;
    }
    /* A ramp can settle one or more ULPs short of its target. Test whether
       one actual step changes it, without snapping or changing its timing. */
    int moving = 0;
    if (frames && memcmp(&p->current, &target, sizeof target)) {
        const Controls previous = p->current;
        smooth(p, &target);
        moving = memcmp(&previous, &p->current, sizeof previous) != 0;
    }
    p->stride = moving;
    if (!moving) prepare(p->params, &p->current);
    for (uint32_t pos=0; pos<frames; ) {
        unsigned count = frames-pos < BLOCK_SIZE ? frames-pos : BLOCK_SIZE;
        if (moving) {
            /* current already holds the first step, including after a split. */
            unsigned mask = active_mask(&p->current);
            for (unsigned n=0; n<count; ++n) {
                prepare(p->params+n, &p->current);
                if (pos+n+1 == frames) break;
                smooth(p, &target);
                if (active_mask(&p->current) != mask) {
                    count = n+1;
                    break;
                }
            }
        }
        /* Read both inputs before writing either output for in-place hosts. */
        for (unsigned n=0; n<count; ++n) {
            double l = finite_input(p->port[LEFT][pos+n], 0);
            double r = finite_input(p->port[RIGHT][pos+n], 0);
#if OVERGLINT_STEREO
            p->work.input[0][n] = pair(l,r);
#else
            p->work.input[0][n] = l;
            p->work.input[1][n] = r;
#endif
        }
        for (int g=0; g<GROUPS; ++g) process_block(p,g,count);
        for (unsigned n=0; n<count; ++n) {
#if OVERGLINT_STEREO
            p->port[OUT_L][pos+n] = (float)p->work.input[0][n][0];
            p->port[OUT_R][pos+n] = (float)p->work.input[0][n][1];
#else
            p->port[OUT_L][pos+n] = (float)p->work.input[0][n];
            p->port[OUT_R][pos+n] = (float)p->work.input[1][n];
#endif
        }
        pos += count;
    }
    // MOD needs dB conversion once per display frame. Hosts without the
    // Atom ports retain a scalar update for every run, including zero frames.
    if(p->panel.managed && p->panel.active && !p->panel.due)return;
    float levels[METER_COUNT];
    for (int i=0; i<8; i++) {
        int port = i<4 ? BAND_LOW+i : DYNO_METER_LOW+i-4;
        double meter = p->channels[0].meter[i];
        for (int g=1; g<GROUPS; ++g) meter = fmax(meter, p->channels[g].meter[i]);
        levels[i]=p->panel.active ? (float)(20*log10(fmax(0.000251188643,fmin(1,meter)))) : -72.f;
        if(p->port[port])*p->port[port]=levels[i];
    }
    meter_send(&p->panel,levels);
}
static const LV2_Descriptor descriptor={"urn:plugarikehitys:a-stretch",instantiate,
    connect_port,activate,run,NULL,free,NULL};
LV2_SYMBOL_EXPORT const LV2_Descriptor *lv2_descriptor(uint32_t i) {
    return i ? NULL : &descriptor;
}
