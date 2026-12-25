/* SPDX-License-Identifier: GPL-3.0-or-later
   cc -std=c99 -O2 -Iinclude tests/lv2_redraw.c -l:libX11.so.6 -l:libcairo.so.2 -lm -o build/redraw
   xvfb-run -a -s '-screen 0 1440x1000x24' build/redraw build/linux/Overglint.lv2
   Use the editor's X connection to synchronize checks without timing sleeps. */
#include "../ui/editor.c"
#include <X11/Xutil.h>
#include <assert.h>

static void update(Editor *e) {
    XSync(e->display,False);
    int status=idle(e);
    assert(!status);
    XSync(e->display,False);
}

static void send_value(Editor *e,int control,float value) {
    event(e,4+control,sizeof value,0,&value);
}

static XImage *capture(Editor *e) {
    XImage *im=XGetImage(e->display,e->window,0,0,e->width,e->height,AllPlanes,ZPixmap);
    assert(im);
    return im;
}

static void check_pixels(const Editor *e,const XImage *a,const XImage *b) {
    /* With fractional scaling, Cairo can round a resampled colour one
       step differently when it processes a smaller source rectangle. */
    int tolerance=(e->scale==1.0 ? 0 : 1);
    for(int y=0;y<a->height;y++){
        const unsigned char *p=(const unsigned char*)a->data+y*a->bytes_per_line;
        const unsigned char *q=(const unsigned char*)b->data+y*b->bytes_per_line;
        int n=a->width*a->bits_per_pixel/8;
        if(memcmp(p,q,n)==0)continue;
        for(int i=0;i<n;i++)assert(abs(p[i]-q[i])<=tolerance);
    }
}

static void check_size(Editor *e,int w,int h) {
    XResizeWindow(e->display,e->parent,w,h);
    update(e);
    update(e); /* ConfigureNotify for the resized child */
    assert(e->width==w && e->height==h);
    XImage *initial=capture(e);

    /* A meter-only frame must leave a mark outside the bars untouched.
       An Expose must subsequently restore the actual panel there. */
    GC gc=XCreateGC(e->display,e->window,0,NULL);
    XSetForeground(e->display,gc,0xff00ff);
    XDrawPoint(e->display,e->window,gc,10,10);
    XFreeGC(e->display,gc);
    for(int i=0;i<4;i++){
        send_value(e,OG_ADDED+i,-6-4*i);
        send_value(e,OG_COLOUR+i,-12-3*i);
    }
    update(e);
    XImage *lit=capture(e);
    assert(XGetPixel(lit,10,10)==0xff00ff);
    for(int s=0;s<2;s++)for(int b=0;b<4;b++){
        int x=(int)(e->offset_x+(og_meter_x(s)+2)*e->scale);
        int y=(int)(e->offset_y+(og_meter_y(b)+2)*e->scale);
        assert(XGetPixel(initial,x,y)!=XGetPixel(lit,x,y));
    }
    XClearArea(e->display,e->window,10,10,1,1,True);
    update(e);
    XImage *restored=capture(e);
    assert(XGetPixel(restored,10,10)==XGetPixel(initial,10,10));

    /* A knob change followed by a meter event must still repaint the knob. */
    send_value(e,OG_AMOUNT,0);
    send_value(e,OG_ADDED,-72);
    update(e);
    XImage *changed=capture(e);
    int x=(int)(e->offset_x+472*e->scale);
    int y=(int)(e->offset_y+548*e->scale);
    assert(XGetPixel(restored,x,y)!=XGetPixel(changed,x,y));
    XDestroyImage(changed);
    send_value(e,OG_AMOUNT,45);
    send_value(e,OG_ADDED,-6);
    update(e);
    XImage *full=capture(e);
    check_pixels(e,restored,full);
    for(int i=0;i<4;i++){
        send_value(e,OG_ADDED+i,-72);
        send_value(e,OG_COLOUR+i,-72);
    }
    update(e);
    XImage *silent=capture(e);
    check_pixels(e,initial,silent);
    XDestroyImage(initial);XDestroyImage(lit);XDestroyImage(restored);
    XDestroyImage(full);XDestroyImage(silent);
    printf("PASS %dx%d: all meters, expose, full redraw and decay\n",w,h);
}

int main(int argc,char **argv) {
    if(argc!=2)return 2;
    Display *d=XOpenDisplay(NULL);
    assert(d);
    Window parent=XCreateSimpleWindow(d,DefaultRootWindow(d),0,0,WIDTH,HEIGHT,0,0,0);
    XMapWindow(d,parent);
    XSync(d,False);
    LV2_Feature feature={LV2_UI__parent,(void*)(uintptr_t)parent};
    const LV2_Feature *features[]={&feature,NULL};
    LV2UI_Widget widget;
    Editor *e=create(&ui,"urn:plugarikehitys:a-stretch",argv[1],NULL,NULL,&widget,features);
    assert(e);
    send_value(e,OG_MODE,0);
    send_value(e,OG_AMOUNT,45);
    check_size(e,WIDTH,HEIGHT);
    check_size(e,1193,839);
    check_size(e,1200,820);
    check_size(e,697,587);
    check_size(e,WIDTH,HEIGHT);
    cleanup(e);
    XDestroyWindow(d,parent);
    XCloseDisplay(d);
    return 0;
}
