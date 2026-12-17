/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdbool.h>
#include "ui.h"
#include "panel.h"
#include "cairo_api.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH=640, HEIGHT=640, DEFAULT_WIDTH=672, DEFAULT_HEIGHT=672 };
static const double pi=3.141592653589793;
static const unsigned orange=0xf0b765, light=0xf5f2e7, muted=0xb2b9b4, mint=0x70d6ce;
enum { MIX_CONTROL = 2, EXCITER_CONTROL = 17, CONTROL_COUNT = OG_CONTROLS };
static const float minimum[CONTROL_COUNT] = {0,-18,0,-24,0,0,0,0,-18,-18,-18,-18,-1,-1,-1,-1,0,0, 0,-60,0,-24,-24,-24,-24,0,0,0,0,-72,-72,-72,-72};
static const float maximum[CONTROL_COUNT] = {1,18,100,12,0,0,0,0,18,18,18,18,1,1,1,1,100,120, 100,0,2,24,36,24,24,1,1,1,1,0,0,0,0};
static const float defaults[CONTROL_COUNT] = {1,0,100,0,[12]=-1,-1,-1,-1,[OG_MASTER]=-24,1,[OG_SWITCH]=1,1,1,1,-72,-72,-72,-72};
typedef struct {
    Display *display;
    Window window,parent;
    double scale,offset_x,offset_y;
    cairo_surface_t *art,*surface;
    LV2UI_Controller host;
    LV2UI_Write_Function write;
    const LV2UI_Touch *touch;
    float v[CONTROL_COUNT], initial;
    int drag,last_control,last_x,last_y,dirty;
    Time last_click;
} Editor;
static double clamp(double x,double lo,double hi){return fmax(lo,fmin(hi,x));}
static void color(cairo_t *c,unsigned v){
    cairo_set_source_rgb(c,(v>>16)/255.,((v>>8)&255)/255.,(v&255)/255.);
}
static void box(cairo_t *c,double x,double y,double w,double h,unsigned col){
    color(c,col);cairo_rectangle(c,x,y,w,h);cairo_fill(c);
}
static void text(cairo_t *c,const char *s,double cx,double baseline,double size,unsigned col,int bold){
    TextExtents t;
    cairo_select_font_face(c,"Liberation Sans",0,bold);cairo_set_font_size(c,size);
    cairo_text_extents(c,s,&t);color(c,col);cairo_move_to(c,cx-t.advance_x/2,baseline);cairo_show_text(c,s);
}
static bool enabled(const Editor *e,int band){
    float choice=e->v[12+band];
    return choice<-.5 ? (band>=2 || e->v[0]<.5) : choice>=.5;
}
static void layout(Editor *e,int w,int h){
    e->scale=fmin((double)w/WIDTH,(double)h/HEIGHT);
    e->offset_x=(w-WIDTH*e->scale)/2;
    e->offset_y=(h-HEIGHT*e->scale)/2;
    e->dirty=1;
}
static int logical_pixel(int pixel,double offset,double scale){
    return (int)floor((pixel-offset)/scale);
}
static int resize_ui(LV2UI_Feature_Handle handle,int w,int h){
    Editor *e=handle;
    if(!e || w<1 || h<1 || w>65535 || h>65535)return 1;
    XResizeWindow(e->display,e->window,(unsigned)w,(unsigned)h);
    XFlush(e->display);
    return 0;
}
static void draw(Editor *e){
    cairo_t *c=cairo_create(e->surface);
    color(c,0x13202a);cairo_paint(c);
    cairo_translate(c,e->offset_x,e->offset_y);cairo_scale(c,e->scale,e->scale);
    cairo_save(c);cairo_scale(c,.5,.5);cairo_set_source_surface(c,e->art,0,0);cairo_paint(c);cairo_restore(c);
    for(int i=0;i<2;i++){
        bool on=true;
        for(int band=0;band<4;band++) on=on && (enabled(e,band)==(i==0 || band>=2));
        box(c,405+102*i,28,101,39,on?mint:0x27363f);
        text(c,i?"Upper Bands":"All Bands",455+102*i,52,14,on?0x102831:light,on);
    }
    double a=(135+270*(18-e->v[1])/36)*pi/180;
    color(c,orange);cairo_set_line_width(c,5);
    cairo_new_path(c);cairo_arc(c,162,197,60,135*pi/180,a);cairo_stroke(c);
    cairo_move_to(c,162+44*cos(a),197+44*sin(a));
    cairo_line_to(c,162+52*cos(a),197+52*sin(a));cairo_set_line_width(c,3);cairo_stroke(c);
    char buf[32];snprintf(buf,sizeof buf,"%.1f",-40-e->v[1]);
    text(c,buf,162,201,29,light,1);text(c,"dBFS",162,218,10,muted,0);
    for(int row=0; row<2; ++row){
        int i=row ? EXCITER_CONTROL : MIX_CONTROL;
        int y=152+row*94;
        double x=330+273*(e->v[i]-minimum[i])/(maximum[i]-minimum[i]);
        box(c,330,y-2,x-330,5,mint);
        box(c,x-4,y-8,8,17,light);
        snprintf(buf,sizeof buf,row ? "%.1f" : "%.0f %%",row ? (e->v[i]<=110 ? e->v[i]/11 : 10+(e->v[i]-110)/10) : e->v[i]);
        text(c,buf,565,y-22,19,light,0);
    }
    for(int i=0;i<4;i++){
        double n=clamp((e->v[4+i]+72)/72,0,1);
        double x=30+148*i;
        box(c,x,357,132*n,6,i<2?mint:orange);
        snprintf(buf,sizeof buf,"%.1f",-40-e->v[1]+e->v[8+i]);
        bool active=enabled(e,i);
        unsigned ink=active?light:muted;
        box(c,x,330,30,22,active?mint:0x454c49);
        text(c,active?"ON":"OFF",x+15,345,10,active?0x102831:light,1);
        text(c,buf,x+66,426,17,ink,1);
        box(c,x+132*(18+e->v[8+i])/36-3,430,6,11,ink);
    }
    const char *routes[]={"Pre","Parallel","Post"};
    for (int j=0; j<3; ++j) {
        bool on = round(e->v[OG_ROUTE])==j;
        box(c,203+78*j,458,76,28,on ? orange : 0x273b48);
        text(c,routes[j],241+78*j,476,13,on ? 0x102831 : light,1);
        int i = og_global[j];
        double x = og_left(i), pos = og_width(i)*(e->v[i]-minimum[i])/(maximum[i]-minimum[i]);
        box(c,x,519,pos,4,i==OG_OUTPUT ? light : orange);
        box(c,x+pos-3,514,6,14,light);
        snprintf(buf,sizeof buf,i==OG_AMOUNT ? "%.0f %%" : "%.1f",e->v[i]);
        text(c,buf,x+148,507,15,light,1);
    }
    for (int b=0; b<4; ++b) {
        double x = 30+148*b;
        int i = OG_OFFSET+b;
        bool on = e->v[OG_SWITCH+b]>=.5f;
        box(c,x,538,30,22,on ? orange : 0x454c49);
        text(c,on ? "ON" : "OFF",x+15,553,10,on ? 0x102831 : light,1);
        box(c,x,566,132*clamp((e->v[OG_COLOUR+b]+72)/72,0,1),6,orange);
        snprintf(buf,sizeof buf,"%.1f",e->v[OG_MASTER]+e->v[i]-og_sensitivity[b]);
        text(c,buf,x+66,596,16,on ? light : muted,1);
        box(c,x+132*(e->v[i]-minimum[i])/(maximum[i]-minimum[i])-3,602,6,11,on ? orange : muted);
    }
    cairo_destroy(c);cairo_surface_flush(e->surface);e->dirty=0;
}
static void init_values(Editor *e){
    memcpy(e->v,defaults,sizeof defaults);
    for(int i=4;i<8;i++) e->v[i]=-72;
    e->last_control=e->drag=-1; e->dirty=1;
}
static int hit(int x,int y){
    if(x>=405&&x<609&&y>=22&&y<=72)return 0;
    if(x>=28&&x<=297&&y>=99&&y<=280)return 1;
    if(x>=320&&x<=612&&y>=100&&y<=182)return 2;
    if(x>=320&&x<=612&&y>=194&&y<=278)return EXCITER_CONTROL;
    if(y>=324 && y<=355 && x>=28 && x<620)return 12+(x-28)/148;
    if(y>=404 && y<=448 && x>=28 && x<620)return 8+(x-28)/148;
    return og_hit(x,y);
}
static void set(Editor *e,int i,double value){
    float v=(float)clamp(value,minimum[i],maximum[i]);e->v[i]=v;e->dirty=1;
    e->write(e->host,4+i,sizeof v,0,&v);
}
static void touch(Editor *e,int i,bool on){
    if(e->touch)e->touch->touch(e->touch->handle,4+i,on);
}
static void button(Editor *e,XButtonEvent b){
    b.x=logical_pixel(b.x,e->offset_x,e->scale);
    b.y=logical_pixel(b.y,e->offset_y,e->scale);
    int i=hit(b.x,b.y);if(i<0)return;
    if(b.button==4||b.button==5){
        if(!i || (i>=12 && i<16) || i==OG_ROUTE || og_dyn_switch(i))return;
        double step=(i==2||i==EXCITER_CONTROL||i==OG_AMOUNT)?1:.5;
        if(b.state&ShiftMask)step*=.1;
        touch(e,i,true);set(e,i,e->v[i]+step*(b.button==4?1:-1)*(i==1?-1:1));touch(e,i,false);
    }else if(b.button==1){
        touch(e,i,true);
        if(i==OG_ROUTE || og_dyn_switch(i)){
            set(e,i,i==OG_ROUTE ? (b.x-203)/78 : e->v[i]<.5f);
            touch(e,i,false);return;
        }
        if(i>=12 && i<16){
            set(e,i,!enabled(e,i-12));touch(e,i,false);return;
        }
        if(!i){
            set(e,i,b.x>=507);touch(e,i,false);
            for(int j=12;j<16;j++) if(e->v[j]!=-1){
                touch(e,j,true);set(e,j,-1);touch(e,j,false);
            }
            return;
        }
        bool reset=e->last_control==i && b.time-e->last_click<320 && abs(b.x-e->last_x)<5 && abs(b.y-e->last_y)<5;
        e->last_click=b.time;e->last_control=i;e->last_x=b.x;e->last_y=b.y;
        if(reset){set(e,i,defaults[i]);touch(e,i,false);e->last_control=-1;return;}
        e->drag=i;e->initial=e->v[i];
        if(i>1 && !(b.state&ShiftMask))set(e,i,minimum[i]+(b.x-og_left(i))*(maximum[i]-minimum[i])/og_width(i));
    }
}
static int idle(LV2UI_Handle h){
    Editor *e=h;
    while(XPending(e->display)){
        XEvent ev;XNextEvent(e->display,&ev);
        if(ev.type==ConfigureNotify){
            XConfigureEvent size=ev.xconfigure;
            if(size.window==e->parent)resize_ui(e,size.width,size.height);
            if(size.window==e->window){
                cairo_xlib_surface_set_size(e->surface,size.width,size.height);
                layout(e,size.width,size.height);
            }
        }
        if(ev.type==Expose)e->dirty=1;
        if(ev.type==ButtonPress)button(e,ev.xbutton);
        if(ev.type==MotionNotify && e->drag>0){
            int i=e->drag;
            int x=logical_pixel(ev.xmotion.x,e->offset_x,e->scale);
            int y=logical_pixel(ev.xmotion.y,e->offset_y,e->scale);
            double range=maximum[i]-minimum[i];
            if(i==1)set(e,i,e->initial+(y-e->last_y)*range/(ev.xmotion.state&ShiftMask?1500:150));
            else if(ev.xmotion.state&ShiftMask)set(e,i,e->initial+(x-e->last_x)*range/(10*og_width(i)));
            else set(e,i,minimum[i]+(x-og_left(i))*range/og_width(i));
        }
        if(ev.type==ButtonRelease && ev.xbutton.button==1 && e->drag>=0){
            touch(e,e->drag,false);e->drag=-1;
        }
    }
    if(e->dirty){draw(e);XFlush(e->display);}
    return 0;
}
static void cleanup(LV2UI_Handle h){
    Editor *e=h;if(e->surface)cairo_surface_destroy(e->surface);
    if(e->art)cairo_surface_destroy(e->art);
    if(e->window)XDestroyWindow(e->display,e->window);
    if(e->display)XCloseDisplay(e->display);
    free(e);
}
static LV2UI_Handle create(const LV2UI_Descriptor *d,const char *uri,const char *bundle,LV2UI_Write_Function write,LV2UI_Controller host,LV2UI_Widget *widget,const LV2_Feature *const *features){
    (void)d;if(strcmp(uri,"urn:plugarikehitys:a-stretch"))return NULL;
    Editor *e=calloc(1,sizeof *e);if(!e)return NULL;
    Window parent=0; const LV2UI_Resize *resize=NULL;
    for(int i=0;features && features[i];i++){
        const LV2_Feature *f=features[i];
        if(!strcmp(f->URI,LV2_UI__parent))parent=(Window)(uintptr_t)f->data;
        if(!strcmp(f->URI,LV2_UI__touch))e->touch=f->data;
        if(!strcmp(f->URI,LV2_UI__resize))resize=f->data;
    }
    if(!parent||!(e->display=XOpenDisplay(NULL))){cleanup(e);return NULL;}
    XWindowAttributes attr;if(!XGetWindowAttributes(e->display,parent,&attr)){cleanup(e);return NULL;}
    char path[4096];snprintf(path,sizeof path,"%s/modgui/panel.png",bundle);
    e->art=cairo_image_surface_create_from_png(path);if(cairo_surface_status(e->art)){cleanup(e);return NULL;}
    e->parent=parent;layout(e,DEFAULT_WIDTH,DEFAULT_HEIGHT);
    XSelectInput(e->display,parent,StructureNotifyMask);
    e->window=XCreateSimpleWindow(e->display,parent,0,0,DEFAULT_WIDTH,DEFAULT_HEIGHT,0,0,0);
    e->surface=cairo_xlib_surface_create(e->display,e->window,attr.visual,DEFAULT_WIDTH,DEFAULT_HEIGHT);
    if(cairo_surface_status(e->surface)){cleanup(e);return NULL;}
    XSelectInput(e->display,e->window,StructureNotifyMask|ExposureMask|ButtonPressMask|ButtonReleaseMask|ButtonMotionMask);
    e->host=host;e->write=write;init_values(e);
    *widget=(LV2UI_Widget)(uintptr_t)e->window;
    if(resize)resize->ui_resize(resize->handle,DEFAULT_WIDTH,DEFAULT_HEIGHT);
    XMapWindow(e->display,e->window);XFlush(e->display);return e;
}
static void event(LV2UI_Handle h,uint32_t port,uint32_t size,uint32_t fmt,const void *buffer){
    Editor *e=h;
    if(fmt||size!=sizeof(float)||port<4||port>=4+CONTROL_COUNT)return;
    float v=*(const float*)buffer;if(isfinite(v)&&v!=e->v[port-4]){e->v[port-4]=v;e->dirty=1;}
}
static const void *extension(const char *uri){
    static const LV2UI_Resize size={NULL,resize_ui};
    if(!strcmp(uri,LV2_UI__resize))return &size;
    static const LV2UI_Idle_Interface iface={idle};
    return strcmp(uri,LV2_UI__idleInterface)?NULL:&iface;
}
static const LV2UI_Descriptor ui={"urn:plugarikehitys:a-stretch#editor",create,cleanup,event,extension};
LV2_SYMBOL_EXPORT const LV2UI_Descriptor *lv2ui_descriptor(uint32_t i){return i?NULL:&ui;}
#ifdef PANEL_PREVIEW
int main(int argc,char **argv){
    if(argc!=3 && argc!=7)return 1;
    Editor e={0};init_values(&e);e.art=cairo_image_surface_create_from_png(argv[1]);
    if(cairo_surface_status(e.art))return 2;
    if(argc==7)for(int i=0;i<4;i++)e.v[4+i]=(float)atof(argv[3+i]);
    e.surface=cairo_image_surface_create(1,WIDTH*2,HEIGHT*2);
    layout(&e,WIDTH*2,HEIGHT*2);draw(&e);int status=cairo_surface_write_to_png(e.surface,argv[2]);
    cairo_surface_destroy(e.surface); cairo_surface_destroy(e.art); return status;
}
#endif
