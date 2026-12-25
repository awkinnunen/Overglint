/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdbool.h>
#include "ui.h"
#include "panel.h"
#include "cairo_api.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH=OG_WIDTH, HEIGHT=OG_HEIGHT, DEFAULT_WIDTH=WIDTH, DEFAULT_HEIGHT=HEIGHT };
enum { CONTROL_COUNT = OG_CONTROLS };
enum { CLEAN, METERS, PANEL };
static const float defaults[CONTROL_COUNT] = {1,0,100,0,[12]=-1,-1,-1,-1,[OG_MASTER]=-24,1,[OG_SWITCH]=1,1,1,1,-72,-72,-72,-72};
typedef struct {
    Display *display;
    Window window,parent;
    double scale,offset_x,offset_y;
    cairo_surface_t *art,*surface,*frame;
    cairo_t *canvas;
    LV2UI_Controller host;
    LV2UI_Write_Function write;
    const LV2UI_Touch *touch;
    float v[CONTROL_COUNT], initial;
    int drag,last_control,last_x,last_y,dirty,width,height;
    Time last_click;
} Editor;
static void sprite(void* context,double u,double v,double w,double h,double x,double y,double opacity){
    Editor* e=context;
    cairo_t* c=e->canvas;
    cairo_save(c);
    cairo_rectangle(c,x,y,w,h);
    cairo_clip(c);
    cairo_translate(c,x-u,y-v);
    cairo_scale(c,.5,.5);
    cairo_set_source_surface(c,e->art,0,0);
    cairo_paint_with_alpha(c,opacity);
    cairo_restore(c);
}
static void knob(void* context,double x,double f,unsigned col){
    cairo_t* c=((Editor*)context)->canvas;
    const double start=2.356194490192345, end=start+f*4.71238898038469;
    cairo_set_source_rgb(c,(col>>16)/255.,((col>>8)&255)/255.,(col&255)/255.);
    cairo_set_line_cap(c,1);
    cairo_set_line_width(c,4);
    cairo_arc(c,x,548,30,start,end);
    cairo_stroke(c);
    cairo_set_line_width(c,3);
    cairo_move_to(c,x+10*cos(end),548+10*sin(end));
    cairo_line_to(c,x+20*cos(end),548+20*sin(end));
    cairo_stroke(c);
}
static void layout(Editor *e,int w,int h){
    if(w==e->width && h==e->height)return;
    e->width=w;e->height=h;
    e->scale=fmin((double)w/WIDTH,(double)h/HEIGHT);
    e->offset_x=(w-WIDTH*e->scale)/2;
    e->offset_y=(h-HEIGHT*e->scale)/2;
    if(e->frame){cairo_surface_destroy(e->frame);e->frame=NULL;}
    e->dirty=PANEL;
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
static void clip_meters(const Editor *e,cairo_t *c){
    /* Clip on whole device pixels so the edges don't accumulate alpha at
       fractional zoom. Include the unlit part when a bar gets shorter. */
    for(int side=0;side<2;++side)for(int b=0;b<4;++b){
        double x=e->offset_x+og_meter_x(side)*e->scale;
        double y=e->offset_y+og_meter_y(b)*e->scale;
        cairo_rectangle(c,floor(x),floor(y),
                        ceil(x+OG_METER_WIDTH*e->scale)-floor(x),
                        ceil(y+OG_METER_HEIGHT*e->scale)-floor(y));
    }
    cairo_clip(c);
}
static void draw(Editor *e,cairo_surface_t *target){
    cairo_t *c=cairo_create(target);
    if(e->dirty==METERS)clip_meters(e,c);
    cairo_set_source_rgb(c,17/255.,24/255.,28/255.);
    cairo_paint(c);
    cairo_translate(c,e->offset_x,e->offset_y);
    cairo_scale(c,e->scale,e->scale);
    e->canvas=c;
    const OgCanvas canvas={e,sprite,knob};
    og_paint(&canvas,e->v);
    e->canvas=NULL;
    cairo_destroy(c);
}
static int present(Editor *e,bool exposed){
    /* Render off screen. Clearing and drawing sprites on the window itself
       lets the compositor display an incomplete panel between X requests. */
    if(!e->frame){
        cairo_xlib_surface_set_size(e->surface,e->width,e->height);
        e->frame=cairo_surface_create_similar_image(e->surface,CAIRO_FORMAT_RGB24,e->width,e->height);
        if(cairo_surface_status(e->frame))return 1;
    }
    if(e->dirty)draw(e,e->frame);
    cairo_t *c=cairo_create(e->surface);
    if(!exposed && e->dirty==METERS)clip_meters(e,c);
    cairo_set_source_surface(c,e->frame,0,0);
    cairo_paint(c);
    cairo_destroy(c);
    cairo_surface_flush(e->surface);
    XFlush(e->display);
    e->dirty=CLEAN;
    return 0;
}
static void init_values(Editor *e){
    memcpy(e->v,defaults,sizeof defaults);
    for(int i=4;i<8;i++) e->v[i]=-72;
    e->last_control=e->drag=-1; e->dirty=PANEL;
}
static void set(Editor *e,int i,double value){
    float v=(float)value;e->v[i]=v;e->dirty=PANEL;
    e->write(e->host,4+i,sizeof v,0,&v);
}
static void touch(Editor *e,int i,bool on){
    if(e->touch)e->touch->touch(e->touch->handle,4+i,on);
}
static void single(void* context,int i,double value){
    Editor* e=context;
    touch(e,i,true);set(e,i,value);touch(e,i,false);
}
static void button(Editor *e,XButtonEvent b){
    int x=logical_pixel(b.x,e->offset_x,e->scale), y=logical_pixel(b.y,e->offset_y,e->scale);
    int i=og_hit(x,y);
    if(i<0 || e->drag>=0)return;
    if(b.button==4||b.button==5){
        if(!og_button(i))single(e,i,og_wheel(i,e->v[i],b.button==4?1:-1,b.state&ShiftMask));
    }else if(b.button==1){
        if(og_button(i)){
            e->last_control=-1;
            og_press(e->v,i,x,y,single,e);
            return;
        }
        bool reset=e->last_control==i && b.time-e->last_click<320 && abs(x-e->last_x)<5 && abs(y-e->last_y)<5;
        e->last_click=b.time;e->last_control=i;e->last_x=x;e->last_y=y;
        if(reset){single(e,i,defaults[i]);e->last_control=-1;return;}
        e->drag=i;e->initial=e->v[i];
        touch(e,i,true);
        if(!og_dial(i) && !(b.state&ShiftMask))set(e,i,og_drag(i,e->initial,x,y,x,y,0));
    }
}
static int idle(LV2UI_Handle h){
    Editor *e=h;
    bool exposed=false;
    while(XPending(e->display)){
        XEvent ev;XNextEvent(e->display,&ev);
        if(ev.type==ConfigureNotify){
            XConfigureEvent size=ev.xconfigure;
            if(size.window==e->parent)resize_ui(e,size.width,size.height);
            if(size.window==e->window)layout(e,size.width,size.height);
        }
        if(ev.type==Expose)exposed=true;
        if(ev.type==ButtonPress)button(e,ev.xbutton);
        if(ev.type==MotionNotify && e->drag>0){
            int i=e->drag;
            int x=logical_pixel(ev.xmotion.x,e->offset_x,e->scale);
            int y=logical_pixel(ev.xmotion.y,e->offset_y,e->scale);
            set(e,i,og_drag(i,e->initial,e->last_x,e->last_y,x,y,ev.xmotion.state&ShiftMask));
        }
        if(ev.type==ButtonRelease && ev.xbutton.button==1 && e->drag>=0){
            touch(e,e->drag,false);e->drag=-1;
        }
    }
    return (e->dirty || exposed) ? present(e,exposed) : 0;
}
static void cleanup(LV2UI_Handle h){
    Editor *e=h;
    if(e->frame)cairo_surface_destroy(e->frame);
    if(e->surface)cairo_surface_destroy(e->surface);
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
    XSetWindowBackgroundPixmap(e->display,e->window,None);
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
    float v=*(const float*)buffer;
    if(!isfinite(v))return;
    int i=(int)port-4;
    if(og_dial(i) || i==OG_MASTER || i==OG_DRIVE || (i>=OG_TRIM && i<OG_ENABLE) || (i>=OG_OFFSET && i<OG_SWITCH)){
        double a=og_control(i,0),b=og_control(i,1);
        v=(float)fmax(fmin(a,b),fmin(fmax(a,b),v));
    }
    if(v!=e->v[i]){
        e->v[i]=v;
        const bool meter=(i>=OG_ADDED && i<OG_TRIM) || i>=OG_COLOUR;
        if(!meter)e->dirty=PANEL;
        else if(e->dirty==CLEAN)e->dirty=METERS;
    }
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
    if(argc!=3 && argc!=7 && argc!=8)return 1;
    Editor e={0};init_values(&e);e.art=cairo_image_surface_create_from_png(argv[1]);
    if(cairo_surface_status(e.art))return 2;
    if(argc>=7)for(int i=0;i<4;i++)e.v[4+i]=(float)atof(argv[3+i]);
    if(argc==8){
        e.v[OG_AMOUNT]=37;e.v[OG_ROUTE]=(float)atoi(argv[7]);e.v[OG_EXCITER]=82.5;
        e.v[OG_SWITCH]=0;e.v[OG_SWITCH+3]=0;e.v[OG_OUTPUT]=-3;
        for(int i=0;i<4;i++)e.v[OG_COLOUR+i]=-18-10*i;
    }
    e.surface=cairo_image_surface_create(CAIRO_FORMAT_RGB24,WIDTH*2,HEIGHT*2);
    layout(&e,WIDTH*2,HEIGHT*2);draw(&e,e.surface);int status=cairo_surface_write_to_png(e.surface,argv[2]);
    cairo_surface_destroy(e.surface); cairo_surface_destroy(e.art); return status;
}
#endif
