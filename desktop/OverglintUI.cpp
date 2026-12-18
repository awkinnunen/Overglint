/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "DistrhoUI.hpp"
#include "DistrhoPluginUtils.hpp"
#include "OpenGL-include.hpp"
#include "Controls.hpp"
#include "panel.h"
#include "Atlas.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// Only the embedded atlas is decoded. No file or image loading in the DSP.
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STB_IMAGE_IMPLEMENTATION
#include "src/nanovg/stb_image.h"

START_NAMESPACE_DISTRHO
float readMeter(void* plugin, unsigned index) noexcept;
namespace {
using namespace Overglint;
constexpr int meter=OG_ADDED;
// Leave two pixels on each side of the panel seam for linear filtering.
constexpr int tileOrigin = 1020, seam = 1022;
constexpr double pi = 3.141592653589793;

// All sprites use 2x artwork. Split at tile boundaries so the labels in the
// centre of the panel are continuous even on a 1024-pixel OpenGL context.
void sprite(void* context,double u,double v,double w,double h,double x,double y,double opacity) {
    const auto* tiles=static_cast<const GLuint*>(context);
    constexpr double edge=seam/2.;
    if (u<edge && u+w>edge) {
        const double cut=edge-u;
        sprite(context,u,v,cut,h,x,y,opacity);
        sprite(context,edge,v,w-cut,h,x+cut,y,opacity);
        return;
    }
    if (v<edge && v+h>edge) {
        const double cut=edge-v;
        sprite(context,u,v,w,cut,x,y,opacity);
        sprite(context,u,edge,w,h-cut,x,y+cut,opacity);
        return;
    }
    glBindTexture(GL_TEXTURE_2D,tiles[(u>=edge)+2*(v>=edge)]);
    u=2*u-(u>=edge?tileOrigin:0);
    v=2*v-(v>=edge?tileOrigin:0);
    glColor4d(1,1,1,opacity);
    glBegin(GL_QUADS);
    glTexCoord2d(u/1024,v/1024); glVertex2d(x,y);
    glTexCoord2d((u+2*w)/1024,v/1024); glVertex2d(x+w,y);
    glTexCoord2d((u+2*w)/1024,(v+2*h)/1024); glVertex2d(x+w,y+h);
    glTexCoord2d(u/1024,(v+2*h)/1024); glVertex2d(x,y+h);
    glEnd();
}

void knob(void*,double x,double f,unsigned colour) {
    const double end=pi*(.75+1.5*f);
    glDisable(GL_TEXTURE_2D);
    glColor3ub((colour>>16)&255,(colour>>8)&255,colour&255);
    glBegin(GL_TRIANGLE_STRIP);
    for (int j=0;j<=96;++j) {
        double a=pi*(.75+1.5*f*j/96);
        for (double r : {28.,32.}) glVertex2d(x+r*std::cos(a),548+r*std::sin(a));
    }
    glEnd();
    glPushMatrix();
    glTranslated(x,548,0);
    glRotated(end*180/pi,0,0,1);
    glRectd(10,-1.5,20,1.5);
    glPopMatrix();
    glEnable(GL_TEXTURE_2D);
}

struct Layout {
    double scale, left, top;
    Layout(unsigned w, unsigned h) : scale(std::max(.01, std::min(w/double(OG_WIDTH), h/double(OG_HEIGHT)))),
        left((w-OG_WIDTH*scale)/2), top((h-OG_HEIGHT*scale)/2) {}
    double x(double px) const { return (px-left)/scale; }
    double y(double py) const { return (py-top)/scale; }
};

static_assert(count == OG_CONTROLS, "The editor requires all audio controls and meters");

class OverglintUI final : public UI {
    GLuint texture[4] = {};
    void* meterSource = nullptr;
    bool traceFrame = std::getenv("OVERGLINT_TRACE_EDITOR") != nullptr;
    float values[count] = {};
    int dragging = -1, last = -1;
    unsigned clickTime = 0;
    double startX = 0, startY = 0, initial = 0;

    bool upload() {
        int w, h, channels;
        auto* pixels = stbi_load_from_memory(embeddedAtlas, sizeof(embeddedAtlas), &w, &h, &channels, 4);
        if (!pixels) return false;
        // A Windows software OpenGL context can be limited to 1024 pixels.
        // Split the 2048-square atlas without reducing label or panel detail.
        glGenTextures(4, texture);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, w);
        bool valid = w == 2048 && h == 2048;
        for (int i=0; valid && i<4; ++i) {
            glBindTexture(GL_TEXTURE_2D, texture[i]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1024, 1024, 0, GL_RGBA,
                         GL_UNSIGNED_BYTE, pixels + 4*tileOrigin*((i%2)+(i/2)*w));
            GLint width = 0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
            valid = width == 1024;
        }
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        stbi_image_free(pixels);
        if (!valid) {
            glDeleteTextures(4, texture);
            for (auto& id : texture) id = 0;
        }
        return valid;
    }

    void uiIdle() override {
        if (meterSource)
            for (unsigned i=0; i<4; ++i) {
                parameterChanged(meter+i, readMeter(meterSource, i));
                parameterChanged(OG_COLOUR+i, readMeter(meterSource, 4+i));
            }
    }

    void parameterChanged(uint32_t i, float value) override {
        if (i >= count || !std::isfinite(value)) return;
        const auto& c = controls[i];
        value = std::max(c.low, std::min(value, c.high));
        if (values[i] == value) return;
        values[i] = value;
        repaint();
    }

    void change(int i, double value) {
        parameterChanged(i, float(value));
        setParameterValue(i, values[i]);
    }

    void single(int i, double value) {
        editParameter(i, true);
        change(i, value);
        editParameter(i, false);
    }

    static void send(void* context,int i,double value) {
        static_cast<OverglintUI*>(context)->single(i,value);
    }

    void slide(double x,double y,bool fine) {
        change(dragging,og_drag(dragging,initial,startX,startY,x,y,fine));
    }

    void finish() {
        if (dragging < 0) return;
        editParameter(dragging, false);
        dragging = -1;
    }

    bool onMouse(const MouseEvent& e) override {
        if (e.button != 1) return false;
        const bool active = dragging >= 0;
        finish();
        if (!e.press) return active;
        const Layout layout(getWidth(), getHeight());
        const double x = layout.x(e.pos.getX()), y = layout.y(e.pos.getY());
        const int i = og_hit(x,y);
        if (i < 0) return false;
        if (og_button(i)) {
            og_press(values,i,x,y,send,this);
            last=-1;
        } else if (last == i && e.time-clickTime < 320 &&
                   std::abs(x-startX) < 5 && std::abs(y-startY) < 5) {
            single(i, controls[i].initial);
            last = -1;
        } else {
            last = dragging = i;
            startX = x;
            startY = y;
            clickTime = e.time;
            initial = values[i];
            editParameter(i, true);
            if (!og_dial(i) && !(e.mod & kModifierShift)) slide(x, y, false);
        }
        return true;
    }

    bool onMotion(const MotionEvent& e) override {
        if (dragging < 0) return false;
        const Layout layout(getWidth(), getHeight());
        slide(layout.x(e.pos.getX()), layout.y(e.pos.getY()), e.mod & kModifierShift);
        return true;
    }

    bool onScroll(const ScrollEvent& e) override {
        if (dragging >= 0) return false;
        const Layout layout(getWidth(), getHeight());
        const int i = og_hit(layout.x(e.pos.getX()), layout.y(e.pos.getY()));
        if (i<0 || og_button(i)) return false;
        single(i,og_wheel(i,values[i],e.delta.getY(),e.mod & kModifierShift));
        return true;
    }

    // Optional first-frame diagnostics for hosts without screen-capture access.
    // Read four pixels of our own OpenGL surface, never the system desktop.
    void reportFrame(const Layout& layout) {
        GLint view[4] = {};
        glGetIntegerv(GL_VIEWPORT, view);
        if (view[2] <= 0 || view[3] <= 0) return;
        const auto sample = [&](double x, double y) {
            GLubyte pixel[4] = {};
            const int px = int((layout.left+x*layout.scale)*view[2]/getWidth());
            const int py = int((layout.top+y*layout.scale)*view[3]/getHeight());
            glReadPixels(view[0]+px, view[1]+view[3]-1-py, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            return (unsigned(pixel[0])<<16) | (unsigned(pixel[1])<<8) | pixel[2];
        };
        const unsigned panel = sample(370,265);
        const unsigned dyno = sample(579,230);
        const unsigned upward = sample(27,382);
        const unsigned button = sample(370,145);
        std::fprintf(stderr, "Overglint frame %dx%d %06x %06x %06x %06x\n",
                     view[2], view[3], panel, dyno, upward, button);
        traceFrame = false;
    }

    void onDisplay() override {
        if (!texture[0] && !upload()) return;
        const Layout layout(getWidth(), getHeight());
        glPushMatrix();
        glTranslated(layout.left, layout.top, 0);
        glScaled(layout.scale, layout.scale, 1);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_TEXTURE_2D);
        const OgCanvas canvas={texture,sprite,knob};
        og_paint(&canvas,values);
        glDisable(GL_TEXTURE_2D);
        glPopMatrix();
        glBindTexture(GL_TEXTURE_2D,0);
        if (traceFrame && getWidth() && getHeight()) reportFrame(layout);
    }

public:
    OverglintUI() {
        for (unsigned i=0; i<count; ++i) values[i] = controls[i].initial;
        if (std::strcmp(getPluginFormatName(), "VST3") == 0)
            meterSource = getPluginInstancePointer();
        setGeometryConstraints(OG_WIDTH, OG_HEIGHT, true);
    }
    ~OverglintUI() override {
        finish();
        if (texture[0]) glDeleteTextures(4, texture);
    }
};
}
UI* createUI() { return new OverglintUI(); }
END_NAMESPACE_DISTRHO
