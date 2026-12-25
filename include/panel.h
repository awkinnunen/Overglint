/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OVERGLINT_PANEL_H
#define OVERGLINT_PANEL_H

#include <math.h>
#include <stdio.h>
#include <string.h>

/* Zero-based control indices after the four audio ports. Both native UIs
   share the drawing, pointer mapping and parameter conversions. */
enum {
    OG_WIDTH=884, OG_HEIGHT=656,
    OG_MODE=0, OG_DRIVE, OG_MIX, OG_OUTPUT, OG_ADDED, OG_TRIM=8, OG_ENABLE=12,
    OG_EXCITER=17, OG_AMOUNT, OG_MASTER, OG_ROUTE, OG_OFFSET, OG_SWITCH=25,
    OG_COLOUR=29, OG_CONTROLS=33, OG_DYNO_GROUP
};
static const int og_knobs[] = {OG_MIX, OG_EXCITER, OG_AMOUNT, OG_OUTPUT};
static const int og_centres[] = {79,287,502,738};
static const unsigned og_colours[] = {0x68e0cd,0xe7d3a3,0xffb36c,0xe5ecee};
static const int og_sensitivity[] = {6,0,18,30};

static inline double og_clip(double v) { return fmax(0,fmin(1,v)); }
static inline int og_up(const float* v,int b) {
    return v[OG_ENABLE+b]<-.5 ? b>=2 || v[OG_MODE]<.5 : v[OG_ENABLE+b]>=.5;
}
static inline int og_dial(int i) {
    return i==OG_MIX || i==OG_OUTPUT || i==OG_EXCITER || i==OG_AMOUNT;
}
static inline int og_button(int i) {
    return i==OG_MODE || i==OG_ROUTE || i==OG_DYNO_GROUP ||
           (i>=OG_ENABLE && i<OG_ENABLE+4) || (i>=OG_SWITCH && i<OG_COLOUR);
}
static inline int og_hit(double x,double y) {
    if (x<0 || x>=OG_WIDTH) return -1;
    if (y>=110 && y<183 && x>=354 && x<530) return OG_ROUTE;
    if (y>=114 && y<144) {
        if (x>=223 && x<314) return OG_MODE;
        if (x>=775 && x<866) return OG_DYNO_GROUP;
    }
    if (y>=148 && y<189) {
        if (x>=73 && x<316) return OG_DRIVE;
        if (x>=625 && x<868) return OG_MASTER;
    }
    if (y>=192 && y<496) {
        const int b=(int)((y-192)/76);
        if (fabs(y-(231+76*b))>24) return -1;
        if (x>=16 && x<68) return OG_ENABLE+b;
        if (x>=69 && x<316) return OG_TRIM+b;
        if (x>=568 && x<620) return OG_SWITCH+b;
        if (x>=621 && x<868) return OG_OFFSET+b;
    }
    if (y>=505 && y<592) return og_knobs[(int)(x/221)];
    return -1;
}
static inline double og_left(int i) {
    return i==OG_DRIVE ? 79 : i==OG_MASTER ? 631 : i>=OG_OFFSET ? 627 : 75;
}
static inline double og_width(int i) { return i==OG_DRIVE || i==OG_MASTER ? 165 : 169; }
static inline double og_dial_value(double pct) { return pct<=110 ? pct/11 : 10+(pct-110)/10; }
static inline double og_fraction(int i,double value) {
    if (i==OG_DRIVE) return (18-value)/36;
    if (i==OG_MASTER) return (60+value)/60;
    if (i==OG_OUTPUT) return (24+value)/36;
    if (i==OG_EXCITER) return og_dial_value(value)/11;
    if (i>=OG_OFFSET) return (24+value)/(i==OG_OFFSET+1?60:48);
    if (i>=OG_TRIM && i<OG_ENABLE) return (18+value)/36;
    return value/100;
}
static inline double og_control(int i,double f) {
    f=og_clip(f);
    if (i==OG_DRIVE) return 18-f*36;
    if (i==OG_MASTER) return f*60-60;
    if (i==OG_OUTPUT) return f*36-24;
    if (i==OG_EXCITER) return f*11<=10 ? f*121 : 10+f*110;
    if (i>=OG_OFFSET) return f*(i==OG_OFFSET+1?60:48)-24;
    if (i>=OG_TRIM && i<OG_ENABLE) return f*36-18;
    return f*100;
}
static inline double og_drag(int i,double start,double sx,double sy,double x,double y,int fine) {
    double f=og_fraction(i,start);
    if (og_dial(i)) f+=(sy-y)/(fine?1200:140);
    else if (fine) f+=(x-sx)/(10*og_width(i));
    else f=(x-og_left(i))/og_width(i);
    return og_control(i,f);
}
static inline double og_wheel(int i,double value,double delta,int fine) {
    if (fine) delta*=.1;
    if (i==OG_EXCITER) return og_control(i,(og_dial_value(value)+delta*.1)/11);
    const double next=value+delta*(i==OG_DRIVE?-.5:i==OG_MIX || i==OG_AMOUNT?1:.5);
    return og_control(i,og_fraction(i,next));
}
typedef void (*OgSet)(void*,int,double);
static inline void og_press(const float* v,int i,double x,double y,OgSet send,void* context) {
    if (i==OG_MODE) {
        send(context,OG_MODE,x>=261);
        for (int j=OG_ENABLE;j<OG_ENABLE+4;++j)
            if (v[j]!=-1) send(context,j,-1);
    } else if (i==OG_DYNO_GROUP) {
        for (int j=OG_SWITCH;j<OG_COLOUR;++j)
            if ((v[j]>=.5)!=(x<813)) send(context,j,x<813);
    } else if (i==OG_ROUTE) send(context,i,y<135?0:y<159?1:2);
    else if (i>=OG_SWITCH) send(context,i,v[i]<.5);
    else send(context,i,!og_up(v,i-OG_ENABLE));
}

/* Sprites in ui/art.py use double-density pixels. Positions in this API
   are logical coordinates for both source and destination rectangles. */
typedef struct {
    void* context;
    void (*sprite)(void*,double,double,double,double,double,double,double);
    void (*knob)(void*,double,double,unsigned);
} OgCanvas;
static inline void og_sprite(const OgCanvas* c,double u,double v,double w,double h,
                             double x,double y,double opacity) {
    if (w>0) c->sprite(c->context,u,v,w,h,x,y,opacity);
}
static inline void og_number(const OgCanvas* c,double value,int col,double x,double y,
                             double alpha,int dial) {
    char text[32];
    const int n=(int)floor(fabs(value)*10+.5);
    const char* sign=value<0 && n ? "-" : "";
    const char* suffix=dial==1 ? " / 11" : dial==3 ? " dB" : dial>=0 ? "%" : "";
    if ((dial==0 || dial==2) && n%10==0) snprintf(text,sizeof text,"%d%%",n/10);
    else snprintf(text,sizeof text,"%s%d.%d%s",sign,n/10,n%10,suffix);
    const char glyphs[]="0123456789-.%/dB";
    if (dial<0) x-=9.5*strlen(text);
    for (const char* p=text;*p;++p,x+=9.5) {
        const char* g=strchr(glyphs,*p);
        if (g) og_sprite(c,12*(g-glyphs),902+24*col,12,22,x-1,y-11,alpha);
    }
}
static inline void og_slider(const OgCanvas* c,const float* v,int i,int side,int y,
                             int enabled,double db) {
    const double x=og_left(i), w=og_width(i), f=og_clip(og_fraction(i,v[i]));
    const double alpha=enabled?1:.42;
    og_sprite(c,210,920,w,4,x,y-2,alpha);
    og_sprite(c,210,904+8*side,f*w,4,x,y-2,alpha);
    og_sprite(c,950,811,16,28,x-4+(w-8)*f,y-14,alpha);
    og_number(c,db,side,312+552*side,y,alpha,-1);
}
/* The X11 editor also uses these bounds to refresh just the meter strips. */
enum { OG_METER_WIDTH=169, OG_METER_HEIGHT=4 };
static inline int og_meter_x(int side) { return 75+552*side; }
static inline int og_meter_y(int band) { return 254+76*band; }
static inline void og_meter(const OgCanvas* c,int band,int side,float db) {
    og_sprite(c,210,928+8*side,OG_METER_WIDTH*og_clip((db+72)/72),OG_METER_HEIGHT,
              og_meter_x(side),og_meter_y(band),1);
}
static inline void og_paint(const OgCanvas* c,const float* v) {
    og_sprite(c,0,0,OG_WIDTH,OG_HEIGHT,0,0,1);
    const int route=v[OG_ROUTE]<.5?0:v[OG_ROUTE]<1.5?1:2;
    const double master=-40-v[OG_DRIVE];
    int up=0,dyno=0;
    for (int b=0;b<4;++b) {
        const int u=og_up(v,b), d=v[OG_SWITCH+b]>=.5;
        const int onU=u && v[OG_MIX]>0, onD=d && v[OG_AMOUNT]>0;
        const int diagram=onU && onD ? 3+route : onU+2*onD;
        const int y=231+76*b;
        up|=u<<b;
        dyno|=d<<b;
        og_sprite(c,204*(diagram%3),810+44*(diagram/3),200,40,342,y-11,1);
        og_sprite(c,800+46*u,810,42,30,21,y-15,1);
        og_sprite(c,800+92*d,810,42,30,573,y-15,1);
        og_slider(c,v,OG_TRIM+b,0,y,u,master+v[OG_TRIM+b]);
        og_slider(c,v,OG_OFFSET+b,1,y,d,v[OG_MASTER]+v[OG_OFFSET+b]-og_sensitivity[b]);
        if (onU) og_meter(c,b,0,v[OG_ADDED+b]);
        if (onD) og_meter(c,b,1,v[OG_COLOUR+b]);
    }
    const int hint=v[OG_AMOUNT]<=0?0:v[OG_MIX]<=0?1:!(up&dyno)?2:3+route;
    og_sprite(c,0,660+24*hint,884,22,0,70,1);
    og_sprite(c,618,810+26*route,170,24,357,111+24*route,1);
    og_sprite(c,800,844+28*(up==15?1:up==12?2:0),86,24,226,117,1);
    og_sprite(c,892,844+28*(dyno==15?1:dyno==0?2:0),86,24,777,117,1);
    og_slider(c,v,OG_DRIVE,0,167,1,master);
    og_slider(c,v,OG_MASTER,1,167,1,v[OG_MASTER]);
    for (int j=0;j<4;++j) {
        const int i=og_knobs[j];
        c->knob(c->context,og_centres[j],og_clip(og_fraction(i,v[i])),og_colours[j]);
        og_number(c,i==OG_EXCITER?og_dial_value(v[i]):v[i],j==1?2:j==2?1:j,
                  og_centres[j]+44,558,1,j);
    }
}
#endif
