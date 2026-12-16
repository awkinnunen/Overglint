/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lv2.h"
#include "dsp_sample.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { LEFT, RIGHT, OUT_L, OUT_R, MODE, DRIVE, MIX, OUTPUT, BAND_LOW, BAND_MID, BAND_PRESENCE, BAND_AIR, TRIM_LOW, TRIM_MID, TRIM_PRESENCE, TRIM_AIR, ENABLE_LOW, ENABLE_MID, ENABLE_PRESENCE, ENABLE_AIR, H2_AMOUNT, EXCITER_AMOUNT, PORT_COUNT };
typedef struct { double b0, b1, feedback1, feedback2; } Coeff;
typedef struct { Sample z1, z2; } State;
enum { FIR_SIZE = 16, FIR_MASK = FIR_SIZE - 1 };
typedef struct {
    State feed[4], h2[2], h3[2], h4[9];
    Sample samples[2*FIR_SIZE], odd[2*FIR_SIZE];
    Sample octave_peak;
    unsigned position;
} Exciter;
typedef struct {
    State filter[3], legacy_h2[6];
    Sample peak[4], mean[4];
    Exciter exciter;
} ChannelGroup;
enum { GROUPS = OVERGLINT_STEREO ? 1 : 2 };
typedef struct {
    double trim[4], drive, mix, output, enabled[4], h2, amount;
} Controls;
typedef struct {
    float *port[PORT_COUNT];
    Coeff filters[3], h2_hp, h2_lp, h2_return;
    Coeff h3_return, h4_feed_hp, h4_feed_lp, h4_interstage, h4_lp;
    double fir[FIR_SIZE / 2], h4_release, h3_rate_gain;
    double h2_rate_gain;
    int exciter_active;
    ChannelGroup channels[GROUPS];
    double meter[4], meter_decay;
    double slow, fast, decay, smoothing;
    Controls current;
    double inv_drive, inv_trim[4];
    int fresh;
} Plugin;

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

/* Mirror the 16 samples so both halves are contiguous across the wrap. */
static inline Sample half_sample(const Plugin *p, Sample *history, unsigned pos, Sample x) {
    history[pos] = history[pos+FIR_SIZE] = x;
    const Sample *start = history+pos+1;
    Sample sum = both(0);
    for (unsigned i = 0; i < FIR_SIZE / 2; ++i)
        sum += p->fir[i] * (start[FIR_MASK-i] + start[i]);
    return sum;
}

static Sample third_harmonic(const Plugin *p, Exciter *e, Sample feed) {
    unsigned pos = e->position;
    Sample half = half_sample(p, e->samples, pos, feed);
    /* The integer phase has a 7 + 8 sample delay, already in the input ring. */
    Sample whole = e->samples[pos+1];
    Sample odd = half_sample(p, e->odd, pos, half*half*half);
    Sample down = .5 * (whole*whole*whole + odd);
    e->position = (pos+1) & FIR_MASK;
    return cascade(p->h3_return, e->h3, down);
}

/* Let the exciter use its own registers on AArch64. Inlining the full
   filter bank into run() spills coefficients and states to the stack. */
#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
__attribute__((noinline))
#endif
static Sample harmonics(const Plugin *p, Exciter *e, Sample presence, Sample input) {
    Sample feed = cascade(p->h2_hp, e->feed, presence);
    feed = cascade(p->h2_lp, e->feed+2, feed);
    Sample h2 = cascade(p->h2_return, e->h2, 2.0*feed*feed);

    Sample low = cascade(p->h4_feed_hp, e->h4, input);
    low = cascade(p->h4_feed_lp, e->h4+2, low);
    Sample octave = cascade(p->h4_interstage, e->h4+4, 2.0*low*low);
    e->octave_peak = flush_small(larger(magnitude(octave), e->octave_peak*p->h4_release), 1e-20);
    Sample h4 = cascade(p->h2_return, e->h4+6, 2.0*octave*octave/larger(both(.001),e->octave_peak));
    h4 = filter(p->h4_lp, e->h4+8, h4);

    Sample h3 = p->h3_rate_gain > 0 ? third_harmonic(p, e, feed) : both(0);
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
static Sample process(Plugin *p, ChannelGroup *c, Sample x) {
    const Controls *ctl = &p->current;
    Sample low = filter(p->filters[0], &c->filter[0], x);
    Sample high = filter(p->filters[1], &c->filter[1], x);
    Sample air = filter(p->filters[2], &c->filter[2], x);
    Sample band[4] = {low, x-low-high, high, air};
    Sample extra = both(0), presence = high;
    for (int i=0; i<4; i++) {
        const double knee = .01; /* -40 dB relative to internal peak reference */
        Sample v = band[i]*ctl->drive*ctl->trim[i];
        Sample level = magnitude(v);
        Sample peak = larger(level, c->peak[i]*p->decay);
        Sample target = .75*peak + .25*level;
        Sample difference = target-c->mean[i];
        Sample speed = smaller(both(1), magnitude(difference)/(4*knee+c->mean[i]));
        Sample alpha = p->slow+(p->fast-p->slow)*speed*speed;
        c->mean[i] = flush_small(c->mean[i]+alpha*difference, 1e-20);
        c->peak[i] = flush_small(peak, 1e-20);

        /* Keep the detector warm while muted, including during mode changes. */
        if (ctl->enabled[i] == 0) continue;
        Sample ratio = c->mean[i]*(1.0/knee);
        Sample gain = (i==3 ? 2.85 : 2.16227766)/root(1.0+ratio*ratio);
        /* Symmetric transient limiting applies only to the differential path. */
        Sample correction = smaller(both(.065),larger(both(-.065),v*gain));
        Sample branch = ctl->enabled[i]*correction*p->inv_trim[i];
        extra += branch;
        if (i == 2) presence += branch*p->inv_drive;
        if (p->port[BAND_LOW+i]) {
            double level_out = stereo_peak(magnitude(branch))*ctl->mix*ctl->output*p->inv_drive;
            if (level_out > p->meter[i]) p->meter[i] = level_out;
        }
    }
    Sample wet = extra*p->inv_drive;
    if (ctl->h2 > 1e-10) {
        Sample feed = cascade(p->h2_hp, c->legacy_h2, x);
        feed = cascade(p->h2_lp, c->legacy_h2+2, feed);
        wet += ctl->h2*cascade(p->h2_return, c->legacy_h2+4, 2.0*feed*feed);
    }
    if (p->exciter_active)
        wet += ctl->amount * harmonics(p, &c->exciter, presence, x);
    return ctl->output*(x+ctl->mix*wet);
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
    double fraction = .0075 * control(p,EXCITER_AMOUNT,0,100,0);
    t.amount = 8*fraction*exp2(8*fmax(0,fraction-.5))*p->h2_rate_gain;
    int full = control(p,MODE,0,1,1)<.5;
    for(int i=0; i<4; i++) {
        double choice = control(p,ENABLE_LOW+i,-1,1,-1);
        t.enabled[i] = choice<-.5 ? (full || i>=2) : choice>=.5;
        t.trim[i] = pow(10,-control(p,TRIM_LOW+i,-18,18,0)/20);
    }
    return t;
}

static void prepare(Plugin *p) {
    p->inv_drive = 1.0/p->current.drive;
    for (int i=0; i<4; ++i) p->inv_trim[i] = 1.0/p->current.trim[i];
    p->exciter_active = p->current.amount > 1e-10;
}

static void smooth(Plugin *p, const Controls *target) {
    Controls *c = &p->current;
    double a = p->smoothing;
    double previous_h2 = c->h2;
    c->h2 = ramp(c->h2, target->h2, a);
    c->amount = ramp(c->amount, target->amount, a);
    if (c->h2 <= 1e-10 && previous_h2 > 1e-10)
        for (int i=0; i<GROUPS; ++i)
            memset(p->channels[i].legacy_h2, 0, sizeof p->channels[i].legacy_h2);
    if (c->amount <= 1e-10 && p->exciter_active)
        for (int i=0; i<GROUPS; ++i)
            memset(&p->channels[i].exciter, 0, sizeof(Exciter));
    c->drive += a*(target->drive-c->drive);
    c->output += a*(target->output-c->output);
    c->mix = ramp(c->mix, target->mix, a);
    for (int i=0; i<4; ++i) {
        c->trim[i] += a*(target->trim[i]-c->trim[i]);
        c->enabled[i] = ramp(c->enabled[i], target->enabled[i], a);
    }
    prepare(p);
}

static void run(LV2_Handle h,uint32_t frames) {
    Plugin *p = h;
    const Controls target = read_controls(p);
    if (p->fresh) {
        p->current = target;
        prepare(p);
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
    for (uint32_t n=0; n<frames; ++n) {
        if (moving && n) smooth(p, &target);
        for (int i=0; i<4; i++)
            p->meter[i] = p->meter[i]<1e-12 ? 0 : p->meter[i]*p->meter_decay;
        double l = finite_input(p->port[LEFT][n], 0);
        double r = finite_input(p->port[RIGHT][n], 0);
#if OVERGLINT_STEREO
        Sample y = process(p, &p->channels[0], pair(l,r));
        p->port[OUT_L][n] = (float)y[0];
        p->port[OUT_R][n] = (float)y[1];
#else
        p->port[OUT_L][n] = (float)process(p, &p->channels[0], l);
        p->port[OUT_R][n] = (float)process(p, &p->channels[1], r);
#endif
    }
    for (int i=0; i<4; i++) if (p->port[BAND_LOW+i])
        *p->port[BAND_LOW+i] = (float)(20*log10(fmax(0.000251188643,fmin(1,p->meter[i]))));
}
static const LV2_Descriptor descriptor={"urn:plugarikehitys:a-stretch",instantiate,
    connect_port,activate,run,NULL,free,NULL};
LV2_SYMBOL_EXPORT const LV2_Descriptor *lv2_descriptor(uint32_t i) {
    return i ? NULL : &descriptor;
}
