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
constexpr unsigned paper = 0xf5f2e7, mint = 0x70d6ce, gold = 0xf0b765, muted = 0xb2b9b4;
constexpr int mode = 0, drive = 1, mix = 2, meter = 4, offset = 8, toggle = 12, exciter = 17;
// Leave two pixels on each side of the panel seam for linear filtering.
constexpr int tileOrigin = 1020, seam = 1022;
constexpr double pi = 3.141592653589793;

void ink(unsigned color) {
    glColor3ub((color >> 16) & 255, (color >> 8) & 255, color & 255);
}

void box(double x, double y, double w, double h, unsigned color) {
    ink(color);
    glRectd(x, y, x + w, y + h);
}

void sprite(double u, double v, double w, double h, double x, double y,
            double scale, unsigned color) {
    ink(color);
    glEnable(GL_TEXTURE_2D);
    if (u >= seam) u -= tileOrigin;
    if (v >= seam) v -= tileOrigin;
    glBegin(GL_QUADS);
    glTexCoord2d(u/1024, v/1024);         glVertex2d(x,y);
    glTexCoord2d((u+w)/1024, v/1024);     glVertex2d(x+w*scale,y);
    glTexCoord2d((u+w)/1024, (v+h)/1024); glVertex2d(x+w*scale,y+h*scale);
    glTexCoord2d(u/1024, (v+h)/1024);     glVertex2d(x,y+h*scale);
    glEnd();
    glDisable(GL_TEXTURE_2D);
}

void label(int id, double x, double y, double size, unsigned color) {
    const double s = size / 40;
    sprite(1320, 112 + 80*id, 384, 64, x-192*s, y-32*s, s, color);
}

void number(double value, bool percent, double x, double y, double size, unsigned color) {
    char text[24];
    // Integer formatting avoids changing the decimal point in other locales.
    const int tenths = int(std::round(std::abs(value)*10));
    if (percent)
        std::snprintf(text, sizeof(text), "%d%%", int(std::round(value)));
    else
        std::snprintf(text, sizeof(text), "%s%d.%d", value < 0 ? "-" : "", tenths/10, tenths%10);
    const char chars[] = "0123456789-.%";
    const auto advance = [](char c) { return c == '.' ? 22 : c == '-' ? 26 : c == '%' ? 65 : 42; };
    const double s = size/64;
    for (const char* p = text; *p; ++p) x -= s*advance(*p)/2;
    for (const char* p = text; *p; ++p) {
        const double half = s*advance(*p)/2;
        const int index = int(std::strchr(chars, *p) - chars);
        sprite(1292 + index*56, 8, 56, 80, x+half-28*s, y-40*s, s, color);
        x += 2*half;
    }
}

struct Layout {
    double scale, left, top;
    Layout(unsigned w, unsigned h) : scale(std::max(.01, std::min(w/640., h/640.))),
        left((w-640*scale)/2), top((h-640*scale)/2) {}
    double x(double px) const { return (px-left)/scale; }
    double y(double py) const { return (py-top)/scale; }
};

int hit(double x, double y) {
    if (x >= 405 && x < 609 && y >= 23 && y <= 72) return mode;
    if (x >= 28 && x <= 297 && y >= 99 && y <= 280) return drive;
    if (x >= 320 && x <= 612) {
        if (y >= 100 && y <= 182) return mix;
        if (y >= 194 && y <= 278) return exciter;
    }
    if (x >= 28 && x < 620) {
        const int band = int((x-28)/148);
        if (y >= 324 && y <= 355) return toggle + band;
        if (y >= 404 && y <= 448) return offset + band;
    }
    return og_hit(x,y);
}

bool isSwitch(int i) { return i >= toggle && i < toggle+4; }
static_assert(count == OG_CONTROLS, "The editor requires all audio controls and meters");

class OverglintUI final : public UI {
    GLuint texture[4] = {};
    void* meterSource = nullptr;
    bool traceFrame = std::getenv("OVERGLINT_TRACE_EDITOR") != nullptr;
    float values[count] = {};
    int dragging = -1, last = -1;
    unsigned clickTime = 0;
    double startX = 0, startY = 0, initial = 0;

    bool enabled(int band) const {
        const float state = values[toggle+band];
        return state < -.5f ? band >= 2 || values[mode] < .5f : state >= .5f;
    }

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

    void slide(double x, double y, bool fine) {
        const int i = dragging;
        const auto& c = controls[i];
        const double width = og_width(i);
        const double left = og_left(i);
        const double span = c.high-c.low;
        if (i == drive) change(i, initial + (y-startY)*span/(fine ? 1500 : 150));
        else if (fine) change(i, initial + (x-startX)*span/(10*width));
        else change(i, c.low + (x-left)*span/width);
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
        const int i = hit(x,y);
        if (i < 0) return false;
        if (i == mode) {
            single(mode, x >= 507);
            for (int j = toggle; j < toggle+4; ++j)
                if (values[j] != -1) single(j, -1);
            last = -1;
        } else if (i == OG_ROUTE || og_dyn_switch(i)) {
            single(i, i == OG_ROUTE ? int((x-203)/78) : values[i]<.5f);
            last = -1;
        } else if (isSwitch(i)) {
            single(i, !enabled(i-toggle));
            last = -1;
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
            if (i != drive && !(e.mod & kModifierShift)) slide(x, y, false);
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
        const int i = hit(layout.x(e.pos.getX()), layout.y(e.pos.getY()));
        if (i <= mode || isSwitch(i) || i == OG_ROUTE || og_dyn_switch(i)) return false;
        double step = (i == mix || i == exciter || i == OG_AMOUNT) ? 1 : .5;
        if (e.mod & kModifierShift) step *= .1;
        single(i, values[i] + (i == drive ? -step : step)*e.delta.getY());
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
        const unsigned panel = sample(70, 145);
        const unsigned arcColor = sample(102, 197);
        const unsigned mixColor = sample(412, 152);
        const unsigned button = sample(518, 35);
        std::fprintf(stderr, "Overglint frame %dx%d %06x %06x %06x %06x\n",
                     view[2], view[3], panel, arcColor, mixColor, button);
        traceFrame = false;
    }

    void onDisplay() override {
        if (!texture[0] && !upload()) return;
        const Layout layout(getWidth(), getHeight());
        glPushMatrix();
        glTranslated(layout.left, layout.top, 0);
        glScaled(layout.scale, layout.scale, 1);
        for (int i=0; i<4; ++i) {
            glBindTexture(GL_TEXTURE_2D, texture[i]);
            double u = (i%2)*seam, v = (i/2)*seam;
            sprite(u,v,u ? 1280-seam : seam,v ? 1280-seam : seam,u*.5,v*.5,.5,0xffffff);
        }
        // The text and digit sprites are in the upper right tile.
        glBindTexture(GL_TEXTURE_2D, texture[1]);
        for (int m=0; m<2; ++m) {
            bool selected = true;
            for (int j=0; j<4; ++j)
                if (enabled(j) != (m == 0 || j >= 2)) selected = false;
            box(405+102*m, 28, 101, 39, selected ? mint : 0x27363f);
            label(m, 455+102*m, 47, 13, selected ? 0x102831 : paper);
        }
        const double threshold = -40-values[drive];
        const double start = 135*pi/180, arc = (18-values[drive])*1.5*pi/36;
        ink(gold);
        glBegin(GL_TRIANGLE_STRIP);
        for (int k=0; k<=96; ++k) {
            const double a = start + arc*k/96;
            for (double r : {57.5, 62.5}) glVertex2d(162+r*std::cos(a),197+r*std::sin(a));
        }
        glEnd();
        glPushMatrix();
        glTranslated(162,197,0);
        glRotated((start+arc)*180/pi,0,0,1);
        box(43,-1.5,10,3,gold);
        glPopMatrix();
        number(threshold, false, 162,192,26,paper);
        label(4,162,214,10,muted);
        for (int i : {mix, exciter}) {
            const double x = 330+273.0*values[i]/controls[i].high, y = i == mix ? 152 : 246;
            box(330,y-2.5,x-330,5,mint);
            box(x-4,y-8.5,8,17,paper);
            number(i == mix ? values[i] : values[i]<=110 ? values[i]/11 : 10+(values[i]-110)/10, i == mix, 565,y-29,18,paper);
        }
        for (int b=0; b<4; ++b) {
            const double x = 30+148*b;
            const unsigned color = enabled(b) ? paper : muted;
            box(x,330,30,22,enabled(b) ? mint : 0x454c49);
            label(enabled(b) ? 2 : 3, x+15,341,10,enabled(b) ? 0x102831 : paper);
            box(x,357,132*(values[meter+b]+72)/72,6,b < 2 ? mint : gold);
            number(threshold+values[offset+b], false, x+66,420,16,color);
            box(x+132*(18+values[offset+b])/36-3,430,6,11,color);
        }
        for (int j=0; j<3; ++j) {
            const bool on = std::round(values[OG_ROUTE]) == j;
            box(203+78*j,458,76,28,on ? gold : 0x273b48);
            label(5+j,241+78*j,472,12,on ? 0x102831 : paper);
            const int i = og_global[j];
            const double x = og_left(i), w = og_width(i);
            const double pos = w*(values[i]-controls[i].low)/(controls[i].high-controls[i].low);
            box(x,519,pos,4,i==OG_OUTPUT ? paper : gold);
            box(x+pos-3,514,6,14,paper);
            number(values[i],i==OG_AMOUNT,x+148,502,15,paper);
        }
        for (int b=0; b<4; ++b) {
            const double x = 30+148*b;
            const bool on = values[OG_SWITCH+b] >= .5f;
            const int i = OG_OFFSET+b;
            box(x,538,30,22,on ? gold : 0x454c49);
            label(on ? 2 : 3,x+15,549,10,on ? 0x102831 : paper);
            box(x,566,132*(values[OG_COLOUR+b]+72)/72,6,gold);
            number(values[OG_MASTER]+values[i]-og_sensitivity[b],false,x+66,591,16,on ? paper : muted);
            box(x+132*(values[i]-controls[i].low)/(controls[i].high-controls[i].low)-3,602,6,11,on ? gold : muted);
        }
        glPopMatrix();
        glBindTexture(GL_TEXTURE_2D, 0);
        if (traceFrame && getWidth() && getHeight()) reportFrame(layout);
    }

public:
    OverglintUI() {
        for (unsigned i=0; i<count; ++i) values[i] = controls[i].initial;
        if (std::strcmp(getPluginFormatName(), "VST3") == 0)
            meterSource = getPluginInstancePointer();
        setGeometryConstraints(640, 640, true);
    }
    ~OverglintUI() override {
        finish();
        if (texture[0]) glDeleteTextures(4, texture);
    }
};
}
UI* createUI() { return new OverglintUI(); }
END_NAMESPACE_DISTRHO
