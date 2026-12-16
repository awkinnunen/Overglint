/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OVERGLINT_DSP_SAMPLE_H
#define OVERGLINT_DSP_SAMPLE_H

/* One lane per channel. All filters, followers and nonlinearities keep
   independent double-precision histories. Only the meters combine lanes. */
#include <math.h>

#if !defined(OVERGLINT_SCALAR) && defined(__aarch64__) && defined(__ARM_NEON)
#include <arm_neon.h>
#define OVERGLINT_STEREO 1
typedef float64x2_t Sample;
static inline Sample pair(double l, double r) { return (Sample){l,r}; }
static inline Sample both(double a) { return vdupq_n_f64(a); }
static inline Sample magnitude(Sample a) { return vabsq_f64(a); }
static inline Sample larger(Sample a, Sample b) { return vmaxq_f64(a,b); }
static inline Sample smaller(Sample a, Sample b) { return vminq_f64(a,b); }
static inline Sample root(Sample a) { return vsqrtq_f64(a); }
static inline double stereo_peak(Sample a) { return vmaxvq_f64(a); }
static inline Sample flush_small(Sample a, double threshold) {
    return vbslq_f64(vcgeq_f64(vabsq_f64(a),both(threshold)),a,both(0));
}
#elif !defined(OVERGLINT_SCALAR) && defined(__SSE2__) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
#include <emmintrin.h>
#define OVERGLINT_STEREO 1
typedef __m128d Sample;
static inline Sample pair(double l, double r) { return _mm_set_pd(r,l); }
static inline Sample both(double a) { return _mm_set1_pd(a); }
static inline Sample magnitude(Sample a) { return _mm_andnot_pd(both(-0.0),a); }
static inline Sample larger(Sample a, Sample b) { return _mm_max_pd(a,b); }
static inline Sample smaller(Sample a, Sample b) { return _mm_min_pd(a,b); }
static inline Sample root(Sample a) { return _mm_sqrt_pd(a); }
static inline double stereo_peak(Sample a) { return a[0] > a[1] ? a[0] : a[1]; }
static inline Sample flush_small(Sample a, double threshold) {
    return _mm_and_pd(_mm_cmpge_pd(magnitude(a),both(threshold)),a);
}
#else
#define OVERGLINT_STEREO 0
typedef double Sample;
static inline Sample both(double a) { return a; }
static inline Sample magnitude(Sample a) { return fabs(a); }
static inline Sample larger(Sample a, Sample b) { return a > b ? a : b; }
static inline Sample smaller(Sample a, Sample b) { return a < b ? a : b; }
static inline Sample root(Sample a) { return sqrt(a); }
static inline double stereo_peak(Sample a) { return a; }
static inline Sample flush_small(Sample a, double threshold) { return fabs(a) < threshold ? 0 : a; }
#endif

#endif
