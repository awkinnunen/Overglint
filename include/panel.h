/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OVERGLINT_PANEL_H
#define OVERGLINT_PANEL_H

/* Zero-based control indices, after the four audio ports. Shared between
   the X11 and OpenGL editors. All geometry is in 640 x 640 logical units. */
enum { OG_OUTPUT=3, OG_AMOUNT=18, OG_MASTER, OG_ROUTE, OG_OFFSET=21,
       OG_SWITCH=25, OG_COLOUR=29, OG_CONTROLS=33 };
static const int og_global[3] = {OG_MASTER, OG_AMOUNT, OG_OUTPUT};
static const int og_sensitivity[4] = {6, 0, 18, 30};

static inline int og_hit(double x, double y) {
    if (y>=455 && y<490 && x>=203 && x<437) return OG_ROUTE;
    if (y>=490 && y<536 && x>=24 && x<624) return og_global[(int)((x-24)/200)];
    if (x>=28 && x<620) {
        int band = (int)((x-28)/148);
        if (y>=536 && y<564) return OG_SWITCH + band;
        if (y>=575 && y<618) return OG_OFFSET + band;
    }
    return -1;
}
static inline int og_dyn_switch(int i) { return i>=OG_SWITCH && i<OG_COLOUR; }
static inline int og_band_offset(int i) { return (i>=8 && i<12) || (i>=OG_OFFSET && i<OG_SWITCH); }
static inline int og_global_slider(int i) { return i==OG_MASTER || i==OG_AMOUNT || i==OG_OUTPUT; }
static inline double og_left(int i) {
    if (og_band_offset(i)) return 30+148*(i-(i<12 ? 8 : OG_OFFSET));
    if (og_global_slider(i)) return i==OG_MASTER ? 30 : i==OG_AMOUNT ? 230 : 430;
    return 330;
}
static inline double og_width(int i) {
    return og_band_offset(i) ? 132 : og_global_slider(i) ? 176 : 273;
}
#endif
