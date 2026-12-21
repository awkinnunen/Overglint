# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a double-density sprite sheet for the three desktop renderers.

The upper left holds the fixed parts of the MOD layout. Each editor draws
the appropriate paths, controls, glyphs and meter segments over that panel.
The knob pointers and arcs are continuous, drawn by the editor at runtime.
"""
from pathlib import Path
import math
import shutil
import cairo

ROOT = Path(__file__).resolve().parents[1]
MINT, GOLD, SAND, ICE = '68e0cd', 'ffb36c', 'e7d3a3', 'e5ecee'
WHITE, MUTED, EDGE, DARK = 'f0f3ef', 'a1b0b8', '374148', '14222a'
INK = (MINT, GOLD, SAND, ICE)
PI = math.pi
surface = cairo.ImageSurface(cairo.FORMAT_ARGB32, 2048, 2048)
c = cairo.Context(surface)
fonts = cairo.FontOptions()
fonts.set_antialias(cairo.ANTIALIAS_GRAY)
c.set_font_options(fonts)
c.scale(2, 2)
c.set_line_cap(cairo.LINE_CAP_ROUND)


def rgb(col):
    return [v/255 for v in bytes.fromhex(col)]


def ink(col):
    if isinstance(col, str):
        c.set_source_rgb(*rgb(col))
    else:
        c.set_source(col)


def gradient(x, y, w, h, start, end):
    g = cairo.LinearGradient(x, y, x+w, y+h)
    g.add_color_stop_rgb(0, *rgb(start))
    g.add_color_stop_rgb(1, *rgb(end))
    return g


def box(x, y, w, h, col, r=0, border=None):
    if border:
        x, y, w, h = x+.5, y+.5, w-1, h-1
    c.new_path()
    if r:
        for i, (a, b) in enumerate(((x+w-r,y+r),(x+w-r,y+h-r),(x+r,y+h-r),(x+r,y+r))):
            c.arc(a, b, r, (i-1)*PI/2, i*PI/2)
        c.close_path()
    else:
        c.rectangle(x, y, w, h)
    ink(col)
    c.fill_preserve()
    if border:
        ink(border)
        c.set_line_width(1)
        c.stroke()
    else:
        c.new_path()


def line(x, y, u, v, col, width=1.5):
    ink(col)
    c.set_line_width(width)
    c.move_to(x, y)
    c.line_to(u, v)
    c.stroke()


def circle(x, y, r, col):
    c.new_path()
    c.arc(x, y, r, 0, PI*2)
    ink(col)
    c.fill()


def label(s, x, y, size, col=WHITE, bold=False, align=.5, spacing=0, mono=False):
    c.select_font_face('Fira Mono' if mono else 'Fira Sans', 0, int(bold))
    c.set_font_size(size)
    ink(col)
    widths = [c.text_extents(l).x_advance for l in s]
    x -= align*(sum(widths) + spacing*(len(s)-1))
    for ch, width in zip(s, widths):
        c.move_to(x, y+size*.34)
        c.show_text(ch)
        x += width+spacing


def diagram(index, x, y):
    c.save()
    c.translate(x, y)
    def node(dyno, cx, cy):
        box(cx-42, cy-8.5, 84, 17, GOLD if dyno else MINT, 4)
        label('Dyno' if dyno else 'Upward Comp', cx, cy, 10, DARK, True)
    wire = '84969f'
    circle(4,20,3,wire)
    line(4,20,41,20,wire)
    line(159,20,196,20,wire)
    ink('a2b0b6')
    c.move_to(193,16)
    c.line_to(200,20)
    c.line_to(193,24)
    c.fill()
    if index == 4:
        for x in (41,159):
            line(x,10,x,30,wire)
        for y in (10,30):
            line(41,y,159,y,wire)
            node(y==30,100,y)
    elif not index:
        line(41,20,75,20,wire)
        line(125,20,159,20,wire)
        label('Bypass',100,20,11,'97a6ae')
    else:
        line(41,20,159,20,wire)
        if index < 3:
            node(index==2,100,20)
        else:
            node(index==3,54,20)
            node(index==5,146,20)
    c.restore()


def panel():
    box(0,0,884,656,'11181c')
    box(0,0,884,656,gradient(0,0,570,252,'273038','192127'),18,'48545c')
    wave = cairo.ImageSurface.create_from_png(str(ROOT/'ui/mark.png'))
    c.save()
    c.translate(23, 15)
    c.scale(0.30, 0.30)
    c.set_source_surface(wave, 0, 0)
    c.get_source().set_filter(cairo.FILTER_BEST)
    c.paint()
    c.restore()
    label('Overglint',74,30,29,WHITE,True,0,-1.3)
    # The desktop host owns bypass. This badge describes the channel layout.
    circle(793,31,4,MINT)
    circle(799,31,4,GOLD)
    label('STEREO',813,31,11,'c5ced1',True,0,1.1)
    box(1,61,882,41,'354047')
    box(1,62,882,39,'11181c')
    box(332,102,220,394,'131b20')
    box(354,108,176,79,'0f1519',9)
    for i, name in enumerate(('PRE','PARALLEL','POST')):
        label(name,442,123+24*i,12,'aab8bf',True,spacing=1.2)
        y = 810+26*i
        box(618,y,170,24,'e8e8db',6)
        label(name,703,y+12,12,'172026',True,spacing=1.2)
    for x,name,col in ((21,'Upward Comp',MINT),(573,'Dyno',GOLD)):
        label(name,x,129,19,col,True,0,-.4)
        label('MASTER',x,160,11,MUTED,True,0,1)
        label('DBFS',x,173,11,MUTED,True,0,1)
    for i,(name,hz,width) in enumerate((('Low','< 80 Hz',27),('Mid','80 Hz – 3 kHz',26),
                                       ('Presence','> 3 kHz',64),('Air','> 9 kHz',20))):
        y = 192+76*i
        box(1,y,882,1,EDGE)
        c.select_font_face('Fira Sans',0,0)
        c.set_font_size(12)
        x = 442-(width+6+c.text_extents(hz).x_advance)*.5
        label(name,x,y+18,15,WHITE,True,0,-.1)
        label(hz,x+width+6,y+19,12,'a7b6be',False,0)
        for origin in (75,627):
            for j in range(24):
                box(origin+7*j,y+62,5,4,'0e1519')
    box(1,496,882,105,gradient(0,496,0,105,'263139','1d252a'))
    box(1,496,882,1,'465059')
    for i,(x,name) in enumerate(zip((79,287,502,738),('Mix','Exciter','Dyno amount','Output'))):
        if i:
            box(221*i,514,1,70,'43505a')
        label(name,x+44,536,14,WHITE,True,0,-.25)
        ink('101619')
        c.set_line_width(4)
        c.new_path()
        c.arc(x,548,30,PI*.75,PI*2.25)
        c.stroke()
        circle(x,549,25,'121619')
        circle(x,547,24,'68727b')
        circle(x,547,23,gradient(0,524,0,46,'53606a','1b2227'))
    box(1,601,882,36,'151d22')
    label('Dyno shows calibrated thresholds in dBFS and colour relative to each band. Mix controls Upward Comp and Exciter.',
          442,619,13,'bbcad0')


def sprites():
    hints = ('Dyno is silent. Raise Dyno amount to hear it.',
             'Mix is zero. Only Dyno can add colour.',
             'No shared bands. Routing changes affect bands with both processors enabled.',
             'Dyno shapes the band before Upward Comp detects and lifts it.',
             'Upward Comp and Dyno each receive the original band.',
             'Dyno receives the original band plus the mixed Upward Comp signal.')
    for i, hint in enumerate(hints):
        label(hint,442,671+24*i,14,'c5ced1')
        diagram(i,204*(i%3),810+44*(i//3))
    for i,col in enumerate(('171e23',MINT,GOLD)):
        x = 800+46*i
        box(x,810,42,30,col,6,col if i else '43505a')
        label('ON' if i else 'OFF',x+21,825,11,'102027' if i else '9daab3',True,spacing=.5)
    for i,(x,name,col) in enumerate(((800,'UPPER',MINT),(892,'NONE',GOLD))):
        for state in range(3):
            y = 844+28*state
            for j,(s,dx,w) in enumerate((('ALL',0,34),(name,38,48))):
                selected = state==j+1
                box(x+dx,y,w,24,'20282e',6,col if selected else '43505a')
                label(s,x+dx+w/2,y+12,10,col if selected else 'cad3d9',True,spacing=.55)
    box(954,815,8,20,'f0f2ed',3,'141b20')
    for row,col in enumerate(INK):
        for j,ch in enumerate('0123456789-.%/dB'):
            label('−' if ch=='-' else ch,6+12*j,913+24*row,17,col,mono=True)
    for i,col in enumerate((MINT,GOLD)):
        box(210,904+8*i,169,4,col)
        for j in range(24):
            box(210+7*j,928+8*i,5,4,col)
    box(210,920,169,4,'47545c')


if __name__ == '__main__':
    panel()
    sprites()
    dest = ROOT/'modgui/panel.png'
    dest.parent.mkdir(exist_ok=True)
    (ROOT/"jsfx").mkdir(exist_ok=True)
    surface.write_to_png(str(dest))
    shutil.copyfile(dest,ROOT/'jsfx/panel.png')
