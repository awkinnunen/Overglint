/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "DistrhoUI.hpp"
#include "DistrhoPluginUtils.hpp"
#include "OpenGL-include.hpp"
#include "Controls.hpp"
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
    Layout(unsigned w, unsigned h) : scale(std::max(.01, std::min(w/640., h/486.))),
        left((w-640*scale)/2), top((h-486*scale)/2) {}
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
    return -1;
}

bool isSwitch(int i) { return i >= toggle && i < toggle+4; }
bool isOffset(int i) { return i >= offset && i < offset+4; }

class OverglintUI final : public UI {
    GLuint texture[2] = {};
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
        // Split the 2048-wide atlas without reducing label or panel detail.
        glGenTextures(2, texture);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, w);
        bool valid = w == 2048 && h == 1024;
        for (int i=0; valid && i<2; ++i) {
            glBindTexture(GL_TEXTURE_2D, texture[i]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1024, h, 0, GL_RGBA,
                         GL_UNSIGNED_BYTE, pixels + 4*tileOrigin*i);
            GLint width = 0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
            valid = width == 1024;
        }
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        stbi_image_free(pixels);
        if (!valid) {
            glDeleteTextures(2, texture);
            texture[0] = texture[1] = 0;
        }
        return valid;
    }

    void uiIdle() override {
        if (meterSource)
            for (unsigned i=0; i<4; ++i)
                parameterChanged(meter+i, readMeter(meterSource, i));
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
        const double width = isOffset(i) ? 132 : 273;
        const double left = isOffset(i) ? 30+148*(i-offset) : 330;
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
        if (i <= mode || isSwitch(i)) return false;
        double step = (i == mix || i == exciter) ? 1 : .5;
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
        glBindTexture(GL_TEXTURE_2D, texture[0]);
        sprite(0,0,seam,972,0,0,.5,0xffffff);
        glBindTexture(GL_TEXTURE_2D, texture[1]);
        sprite(seam,0,1280-seam,972,seam*.5,0,.5,0xffffff);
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
            const double x = 330+2.73*values[i], y = i == mix ? 152 : 246;
            box(330,y-2.5,x-330,5,mint);
            box(x-4,y-8.5,8,17,paper);
            number(values[i], true, 565,y-29,18,paper);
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
        glPopMatrix();
        glBindTexture(GL_TEXTURE_2D, 0);
        if (traceFrame && getWidth() && getHeight()) reportFrame(layout);
    }

public:
    OverglintUI() {
        for (unsigned i=0; i<count; ++i) values[i] = controls[i].initial;
        if (std::strcmp(getPluginFormatName(), "VST3") == 0)
            meterSource = getPluginInstancePointer();
        setGeometryConstraints(640, 486, true);
    }
    ~OverglintUI() override {
        finish();
        if (texture[0]) glDeleteTextures(2, texture);
    }
};
}
UI* createUI() { return new OverglintUI(); }
END_NAMESPACE_DISTRHO
