/* SPDX-License-Identifier: GPL-3.0-or-later
   cc -O2 -std=c99 -Iinclude tests/lv2_compare.c -ldl -lm -o build/compare
   build/compare old.so new.so [bench|board|dyno|controls]
   For timing, use the actual target CPU. No JACK connection is needed. */
#define _POSIX_C_SOURCE 200809L
#include "lv2.h"
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { BLOCK = 256, PORTS = 37, RUNS = 7 };
typedef struct {
    void *lib;
    const LV2_Descriptor *api;
    LV2_Handle instance;
    float port[PORTS], audio[4][BLOCK];
} Host;

static void load(Host *h, const char *path) {
    h->lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    LV2_Descriptor_Function get = h->lib ? (LV2_Descriptor_Function)dlsym(h->lib, "lv2_descriptor") : NULL;
    if (!get) { fprintf(stderr, "%s\n", dlerror()); exit(2); }
    h->api = get(0);
    if (!h->api || strcmp(h->api->URI, "urn:plugarikehitys:a-stretch")) exit(2);
}

static void start(Host *h, double rate, int in_place) {
    /* All Bands, Air off, +18 dB mid threshold, full exciter. */
    const float settings[PORTS] = {
        [4] = 0, .334688f, 59.867216f, 0,
        [12] = 0, 18, 0, 0, 1, 1, -1, 0, 0, 100,
        [23] = -24, 1, [29] = 1, 1, 1, 1
    };
    memcpy(h->port, settings, sizeof settings);
    h->instance = h->api->instantiate(h->api, rate, ".", NULL);
    if (!h->instance) exit(2);
    for (int i = 0; i < PORTS; i++)
        h->api->connect_port(h->instance, i, i < 4 ? h->audio[in_place ? i%2 : i] : &h->port[i]);
    h->api->activate(h->instance);
}

static void fill(Host *h, int block, double rate) {
    unsigned seed = 42 + block;
    for (int n = 0; n < BLOCK; n++) {
        double t = (block*BLOCK+n) * (6.283185307179586/rate);
        seed = 1664525u*seed + 1013904223u;
        double noise = .06 * (seed/2147483648.0-1);
        h->audio[0][n] = .21*sin(83*t)+.06*sin(2450*t)+.09*sin(5100*t)+noise;
        h->audio[1][n] = .14*sin(131*t)-.07*cos(4800*t)-noise;
    }
}

static double difference(float a, float b) {
    if (!isfinite(a) || !isfinite(b)) { fprintf(stderr,"Non-finite output\n"); exit(1); }
    return fabs((double)a-b);
}

static int verify(Host h[2], int dyno) {
    const int rates[] = {24000, 32000, 44100, 48000, 96000};
    double max_audio = 0, max_meter = 0;
    double signal = 0, residual = 0;
    unsigned samples = 0, different = 0;
    for (int r = 0; r < 5; r++) {
        const int in_place = r % 2;
        for (int i = 0; i < 2; i++) start(h+i, rates[r], in_place);
        for (int block = 0; block < 480; block++) {
            int frames = block%5 == 0 ? 17 : BLOCK;
            /* Exercise short tails, FIR history boundaries and non-power-of-two hosts. */
            if (dyno && block % 3 == 1) {
                const int lengths[] = {1, 7, 15, 16, 31, 32, 63, 64, 65, 127, 128, 255};
                frames = lengths[(block/3) % 12];
            }
            fill(h, block, rates[r]);
            if (block >= 350 && block < 400) memset(h->audio, 0, 2*sizeof h->audio[0]);
            if (block == 402) { h->audio[0][0] = NAN; h->audio[1][1] = -INFINITY; }
            memcpy(h[1].audio, h[0].audio, 2*sizeof h->audio[0]);
            for (int i = 0; i < 2; i++) {
                float *p = h[i].port;
                if (block == 80) { p[19]=1; p[13]=-6; p[5]=12; p[7]=-3; p[6]=100; }
                if (block == 150) { p[4]=1; p[16]=p[17]=-1; p[20]=55; p[21]=0; }
                if (block == 270) { p[20]=0; p[21]=50; p[18]=0; p[5]=-14; p[6]=0; }
                if (block == 328) { p[6]=86; p[18]=1; }
                if (dyno) {
                    if (block == 0) {
                        p[5]=5; p[6]=69.5; p[7]=3; p[14]=-7; p[21]=95.7;
                        p[22]=43.5; p[23]=-23.5; p[24]=2; p[26]=24;
                    }
                    if (block == 65) { p[24]=0; p[22]=100; p[21]=120; p[26]=36; }
                    if (block == 118) { p[24]=1; p[23]=-60; p[29]=p[31]=0; }
                    if (block == 205) { p[22]=0; p[24]=2; }
                    if (block == 315) { p[22]=90; p[29]=p[31]=1; p[23]=-20; }
                    if (block == 389) { p[23]=NAN; p[26]=INFINITY; }
                    if (block == 410) { p[24]=0; p[21]=120; p[20]=100; }
                }
                if (block == 400) h[i].api->activate(h[i].instance);
                h[i].api->run(h[i].instance, frames);
            }
            for (int i = 0; i < 2; i++) {
                int out = in_place ? i : i+2;
                for (int n = 0; n < frames; n++) {
                    double d = difference(h[0].audio[out][n], h[1].audio[out][n]);
                    max_audio = fmax(max_audio, d);
                    double x = h[0].audio[out][n];
                    signal += x*x;
                    residual += d*d;
                    different += memcmp(&h[0].audio[out][n], &h[1].audio[out][n], sizeof(float)) != 0;
                    samples++;
                }
            }
            for (int i = 8; i < 12; i++) {
                max_meter = fmax(max_meter, difference(h[0].port[i],h[1].port[i]));
                if (dyno)
                    max_meter = fmax(max_meter, difference(h[0].port[i+25],h[1].port[i+25]));
            }
        }
        for (int i = 0; i < 2; i++) h[i].api->cleanup(h[i].instance);
    }
    printf("Audio: %u/%u samples differ, max delta %.9g FS. Meters: max delta %.9g dB\n",
           different, samples, max_audio, max_meter);
    printf("RMS error %.9g FS, relative %.3f dB\n", sqrt(residual/samples),
           signal > 0 && residual > 0 ? 10*log10(residual/signal) : -INFINITY);
    return max_audio > 1e-6 || max_meter > 1e-4;
}

/* Change one input at a time. A stale cached target can be hidden when
   several knobs move together. Exercise disconnected controls, non-finite
   values, different block sizes and reactivation as well. */
static int verify_controls(Host h[2]) {
    const float probe[PORTS] = {
        [4]=1, 18, 12, -9, [12]=-12, -18, 6, 12,
        [16]=0, 0, 0, 1, 75, 120, 94, -43, 2, -15, 36, 12, -19, 0, 0, 0, 0
    };
    unsigned different = 0, samples = 0;
    double meter = 0;
    for (int j=0; j<2; ++j) {
        start(h+j, 48000, 0);
        h[j].port[22] = 45;
    }
    int block = 0;
    for (int port=4; port<=32; ++port) {
        if (port>=8 && port<=11) continue;
        float old = h[0].port[port];
        for (int step=0; step<32; ++step, ++block) {
            int count = step == 0 ? 0 : step == 1 ? 1 : step % 2 ? 127 : 256;
            fill(h, block, 48000);
            memcpy(h[1].audio, h[0].audio, 2*sizeof h->audio[0]);
            for (int j=0; j<2; ++j) {
                Host *v = h+j;
                if (step==0) v->port[port] = probe[port];
                if (step==8) v->api->connect_port(v->instance,port,NULL);
                if (step==12) {
                    v->port[port] = NAN;
                    v->api->connect_port(v->instance,port,&v->port[port]);
                }
                if (step==14) v->port[port] = INFINITY;
                if (step==16) v->port[port] = 0;
                if (step==20) v->port[port] = old;
                if (step==28) v->api->activate(v->instance);
                v->api->run(v->instance,count);
            }
            for (int i=2; i<4; ++i) {
                for (int n=0; n<count; ++n) {
                    difference(h[0].audio[i][n], h[1].audio[i][n]);
                    different += memcmp(&h[0].audio[i][n], &h[1].audio[i][n], sizeof(float)) != 0;
                    ++samples;
                }
            }
            for (int i=8; i<12; ++i) {
                meter = fmax(meter, difference(h[0].port[i],h[1].port[i]));
                meter = fmax(meter, difference(h[0].port[i+25],h[1].port[i+25]));
            }
        }
    }
    for (int j=0; j<2; ++j) h[j].api->cleanup(h[j].instance);
    printf("Control changes: %u/%u samples differ, max meter delta %.9g dB\n",different,samples,meter);
    return different != 0 || meter != 0;
}

static double now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t)) exit(2);
    return t.tv_sec + t.tv_nsec*1e-9;
}
static int order(const void *pa, const void *pb) {
    double a=*(const double*)pa, b=*(const double*)pb;
    return (a>b)-(a<b);
}
static void benchmark(Host h[2], int exciter, int route, int board) {
    double times[2][RUNS];
    const int count = 250;
    for (int i = 0; i < 2; i++) {
        start(h+i, 48000, 0);
        h[i].port[21] = exciter;
        if (!board) h[i].port[19] = 1;
        if (board == 2) h[i].port[29]=h[i].port[31]=h[i].port[32]=0;
        if (i && route >= 0) {
            h[i].port[22] = 100;
            h[i].port[24] = route;
        }
        fill(h+i, 0, 48000);
        for (int j = 0; j < 80; j++) h[i].api->run(h[i].instance, BLOCK);
    }
    for (int n = 0; n < RUNS; n++) {
        for (int j = 0; j < 2; j++) {
            int i = (n+j)%2;
            double begin = now();
            for (int k = 0; k < count; k++) h[i].api->run(h[i].instance, BLOCK);
            times[i][n] = (now()-begin)*1e9/(count*BLOCK);
        }
    }
    for (int i = 0; i < 2; i++) {
        qsort(times[i], RUNS, sizeof(double), order);
        h[i].api->cleanup(h[i].instance);
    }
    double a = times[0][RUNS/2], b = times[1][RUNS/2];
    printf("Board %d Dyno %d Exciter %3d%%: %.1f -> %.1f ns/stereo frame (%+.1f%%)\n", board, route, exciter, a, b, 100*(b/a-1));
}

int main(int argc, char **argv) {
    if (argc < 3 || argc > 4) return 2;
    Host h[2] = {0};
    for (int i = 0; i < 2; i++) load(h+i, argv[i+1]);
    int fail = argc == 4 && !strcmp(argv[3],"controls")
             ? verify_controls(h) : verify(h, argc == 4 && !strcmp(argv[3],"dyno"));
    if (!fail && argc == 4 && !strcmp(argv[3],"bench")) {
        for (int route=-1; route<=2; route++)
            benchmark(h, 100, route, 0);
        benchmark(h, 0, 1, 0);
    }
    if (!fail && argc == 4 && !strcmp(argv[3],"board")) {
        benchmark(h, 100, -1, 1);
        benchmark(h, 100, 1, 1);
        benchmark(h, 100, 1, 2);
    }
    for (int i = 0; i < 2; i++) dlclose(h[i].lib);
    return fail;
}
