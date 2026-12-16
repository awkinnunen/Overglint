/* SPDX-License-Identifier: GPL-3.0-or-later
   cc -O2 -std=c99 -Iinclude tests/lv2_compare.c -ldl -lm -o build/compare
   build/compare old.so new.so [bench]
   For timing, use the actual target CPU. No JACK connection is needed. */
#define _POSIX_C_SOURCE 200809L
#include "lv2.h"
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { BLOCK = 256, PORTS = 22, RUNS = 7 };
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
        [12] = 0, 18, 0, 0, 1, 1, -1, 0, 0, 100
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

static int verify(Host h[2]) {
    const int rates[] = {24000, 32000, 44100, 48000, 96000};
    double max_audio = 0, max_meter = 0;
    unsigned samples = 0, different = 0;
    for (int r = 0; r < 5; r++) {
        const int in_place = r % 2;
        for (int i = 0; i < 2; i++) start(h+i, rates[r], in_place);
        for (int block = 0; block < 480; block++) {
            int frames = block%5 == 0 ? 17 : BLOCK;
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
                if (block == 400) h[i].api->activate(h[i].instance);
                h[i].api->run(h[i].instance, frames);
            }
            for (int i = 0; i < 2; i++) {
                int out = in_place ? i : i+2;
                for (int n = 0; n < frames; n++) {
                    double d = difference(h[0].audio[out][n], h[1].audio[out][n]);
                    max_audio = fmax(max_audio, d);
                    different += d != 0;
                    samples++;
                }
            }
            for (int i = 8; i < 12; i++)
                max_meter = fmax(max_meter, difference(h[0].port[i],h[1].port[i]));
        }
        for (int i = 0; i < 2; i++) h[i].api->cleanup(h[i].instance);
    }
    printf("Audio: %u/%u samples differ, max delta %.9g FS. Meters: max delta %.9g dB\n",
           different, samples, max_audio, max_meter);
    return max_audio > 1e-6 || max_meter > 1e-4;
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
static void benchmark(Host h[2], int exciter) {
    double times[2][RUNS];
    const int count = 750;
    for (int i = 0; i < 2; i++) {
        start(h+i, 48000, 0);
        h[i].port[21] = exciter;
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
    printf("Exciter %3d%%: %.1f -> %.1f ns/stereo frame (%+.1f%%)\n", exciter, a, b, 100*(b/a-1));
}

int main(int argc, char **argv) {
    if (argc < 3 || argc > 4) return 2;
    Host h[2] = {0};
    for (int i = 0; i < 2; i++) load(h+i, argv[i+1]);
    int fail = verify(h);
    if (!fail && argc == 4 && !strcmp(argv[3],"bench")) {
        benchmark(h, 100);
        benchmark(h, 0);
    }
    for (int i = 0; i < 2; i++) dlclose(h[i].lib);
    return fail;
}
