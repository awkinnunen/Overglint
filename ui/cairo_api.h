/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Cairo's stable C ABI subset used by this X11 client. */
#include <X11/Xlib.h>
typedef struct _cairo cairo_t;
typedef struct _cairo_surface cairo_surface_t;
enum { CAIRO_FORMAT_RGB24 = 1 };
extern cairo_surface_t *cairo_xlib_surface_create(Display*,Drawable,Visual*,int,int);
extern cairo_surface_t *cairo_surface_create_similar_image(cairo_surface_t*,int,int,int);
extern cairo_surface_t *cairo_image_surface_create(int,int,int);
extern cairo_surface_t *cairo_image_surface_create_from_png(const char*);
extern int cairo_surface_write_to_png(cairo_surface_t*,const char*);
extern int cairo_surface_status(cairo_surface_t*);
extern void cairo_surface_destroy(cairo_surface_t*);
extern void cairo_surface_flush(cairo_surface_t*);
extern cairo_t *cairo_create(cairo_surface_t*);
extern void cairo_destroy(cairo_t*);
extern void cairo_save(cairo_t*),cairo_restore(cairo_t*),cairo_paint(cairo_t*);
extern void cairo_xlib_surface_set_size(cairo_surface_t*,int,int);
extern void cairo_translate(cairo_t*,double,double);
extern void cairo_scale(cairo_t*,double,double);
extern void cairo_set_source_surface(cairo_t*,cairo_surface_t*,double,double);
extern void cairo_set_source_rgb(cairo_t*,double,double,double);
extern void cairo_new_path(cairo_t*);
extern void cairo_arc(cairo_t*,double,double,double,double,double);
extern void cairo_rectangle(cairo_t*,double,double,double,double);
extern void cairo_fill(cairo_t*),cairo_stroke(cairo_t*);
extern void cairo_set_line_width(cairo_t*,double);
extern void cairo_move_to(cairo_t*,double,double),cairo_line_to(cairo_t*,double,double);
extern void cairo_select_font_face(cairo_t*,const char*,int,int);
extern void cairo_set_font_size(cairo_t*,double);
extern void cairo_show_text(cairo_t*,const char*);
typedef struct { double x,y,width,height,advance_x,advance_y; } TextExtents;
extern void cairo_text_extents(cairo_t*,const char*,TextExtents*);
extern void cairo_clip(cairo_t*);
extern void cairo_paint_with_alpha(cairo_t*,double);
extern void cairo_set_line_cap(cairo_t*,int);
