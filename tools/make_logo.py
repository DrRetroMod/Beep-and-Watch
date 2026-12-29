#!/usr/bin/env python3
"""Draws the logo, the app icons and the splash screen's digits from one set of shapes.
Run from anywhere after changing the design: python3 tools/make_logo.py (needs Pillow and fontTools; the icns needs a Mac)."""
import os, subprocess, tempfile
from PIL import Image, ImageDraw, ImageFont
from fontTools.ttLib import TTFont
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
A = os.path.join(ROOT, 'assets')
RED, INK, GLASS, GHOST, SHADE = '#A8232B', '#20231C', '#C9CEC0', '#B9BFAD', '#A5AC98'
MARK_H = 31               # as in app/splash.cpp
ON = {'3': 'abcdg', '2': 'abged', '8': 'abcdefg'}
FONT = os.path.join(A, 'Barlow-SemiBold.ttf')

def digit(x, y, w, h, t, segs, skew=.07):
    """Polygons of a seven-segment digit; the ends are cut so that neighbours meet at an angle."""
    m, k, c = y + h / 2, t / 2, .06 * t
    def across(cy): return [(x + k + c, cy), (x + t + c, cy - k), (x + w - t - c, cy - k), (x + w - k - c, cy), (x + w - t - c, cy + k), (x + t + c, cy + k)]
    def down(cx, a, b): return [(cx, a + c), (cx + k, a + k + c), (cx + k, b - k - c), (cx, b - c), (cx - k, b - k - c), (cx - k, a + k + c)]
    l, r, top, bot = x + k, x + w - k, y + k, y + h - k
    all_ = {'a': across(top), 'g': across(m), 'd': across(bot), 'f': down(l, top, m), 'e': down(l, m, bot), 'b': down(r, top, m), 'c': down(r, m, bot)}
    return [[(px + (y + h - py) * skew, py) for px, py in all_[s]] for s in segs]

def digits(x, y, h, on=True):
    w, t = h * .58, h * .165
    out = []
    for i, d in enumerate('32'):
        segs = ON[d] if on else [s for s in ON['8'] if s not in ON[d]]
        out += digit(x + i * h * .78, y, w, h, t, segs)
    return out
def digits_width(h): return h * (.78 + .58 + .07)

def mark(buttons=True):
    """The device: (kind, geometry, colour) on a 108 x 108 field, without the red case behind it."""
    h = MARK_H; x = 54 - digits_width(h) / 2; y = 49 - h / 2 if buttons else 54 - h / 2
    o = 0 if buttons else 5
    s = [('round', (18, 25 + o, 90, 73 + o, 7), INK), ('round', (22, 29 + o, 86, 69 + o, 3.5), GLASS)]
    s += [('poly', p, GHOST) for p in digits(x, y, h, False)]
    s += [('poly', [(a + .9, b + 1.1) for a, b in p], SHADE) for p in digits(x, y, h)]
    s += [('poly', p, INK) for p in digits(x, y, h)]
    if buttons:
        for cx in (29, 79): s += [('circle', (cx, 85, 6.2), INK), ('circle', (cx, 85, 4.9), GLASS)]
    return s

def paint(im, shapes, k, ox=0, oy=0):
    d = ImageDraw.Draw(im)
    for kind, g, c in shapes:
        if kind == 'round': d.rounded_rectangle([ox + g[0] * k, oy + g[1] * k, ox + g[2] * k, oy + g[3] * k], g[4] * k, fill=c)
        elif kind == 'circle': d.ellipse([ox + (g[0] - g[2]) * k, oy + (g[1] - g[2]) * k, ox + (g[0] + g[2]) * k, oy + (g[1] + g[2]) * k], fill=c)
        else: d.polygon([(ox + x * k, oy + y * k) for x, y in g], fill=c)

def svg(shapes, k=1, ox=0, oy=0):
    f = lambda v: ('%.2f' % v).rstrip('0').rstrip('.')
    out = []
    for kind, g, c in shapes:
        if kind == 'round': out.append(f'<rect x="{f(ox + g[0]*k)}" y="{f(oy + g[1]*k)}" width="{f((g[2]-g[0])*k)}" height="{f((g[3]-g[1])*k)}" rx="{f(g[4]*k)}" fill="{c}"/>')
        elif kind == 'circle': out.append(f'<circle cx="{f(ox + g[0]*k)}" cy="{f(oy + g[1]*k)}" r="{f(g[2]*k)}" fill="{c}"/>')
        else: out.append('<path d="M' + 'L'.join(f'{f(ox + x*k)} {f(oy + y*k)}' for x, y in g) + f'Z" fill="{c}"/>')
    return '\n  '.join(out)

def android(shapes, scale):
    """The same as an Android vector, shrunk around the middle so that round masks do not cut it."""
    f = lambda v: ('%.2f' % v).rstrip('0').rstrip('.')
    P = lambda x, y: f'{f(54 + (x - 54) * scale)},{f(54 + (y - 54) * scale)}'
    out = []
    for kind, g, c in shapes:
        if kind == 'poly': d = 'M' + 'L'.join(P(*p) for p in g) + 'z'
        elif kind == 'circle': r = f(g[2] * scale); d = f'M{P(g[0]-g[2], g[1])}a{r},{r} 0 1 0 {f(2*g[2]*scale)},0a{r},{r} 0 1 0 -{f(2*g[2]*scale)},0z'
        else:
            x0, y0, x1, y1, r = g; R = f(r * scale); a = f'A{R},{R} 0 0 1 '
            d = f'M{P(x0+r,y0)}L{P(x1-r,y0)}{a}{P(x1,y0+r)}L{P(x1,y1-r)}{a}{P(x1-r,y1)}L{P(x0+r,y1)}{a}{P(x0,y1-r)}L{P(x0,y0+r)}{a}{P(x0+r,y0)}z'
        out.append(f'    <path android:fillColor="{c}" android:pathData="{d}"/>')
    return '\n'.join(out)

VEC = '<vector xmlns:android="http://schemas.android.com/apk/res/android" android:width="108dp" android:height="108dp" android:viewportWidth="108" android:viewportHeight="108">\n'

def app_icon(n, inset, radius):
    """Red case with the mark. `inset`: empty edge, as macOS wants; both as fractions of the size."""
    S = 4 if n < 512 else 2; N = n * S
    im = Image.new('RGBA', (N, N), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    i = inset * N; w = N - 2 * i
    d.rounded_rectangle([i, i, N - i, N - i], radius * w, fill=RED)
    small = n <= 32
    k = w / (84 if small else 96)                       # tiny icons: larger, without the buttons
    paint(im, mark(not small), k, N / 2 - 54 * k, N / 2 - (54 if small else 58) * k)
    return im.resize((n, n), Image.LANCZOS)

def write(path, text):
    path = os.path.join(ROOT, path); os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, 'w').write(text)

# --- icons
with tempfile.TemporaryDirectory() as t:
    s = os.path.join(t, 'icon.iconset'); os.mkdir(s)
    for p in (16, 32, 128, 256, 512):
        for m in (1, 2): app_icon(p * m, .0977, .2245).save(f'{s}/icon_{p}x{p}{"@2x" if m == 2 else ""}.png')
    try: subprocess.check_call(['iconutil', '-c', 'icns', s, '-o', os.path.join(A, 'icon.icns')])
    except FileNotFoundError: print('no iconutil here: icon.icns left as it was')
app_icon(512, .02, .22).save(os.path.join(A, 'icon.png'), optimize=True)
sizes = [16, 24, 32, 48, 64, 128, 256]
ims = [app_icon(n, .02, .2) for n in sizes]
ims[-1].save(os.path.join(A, 'icon.ico'), sizes=[(n, n) for n in sizes], append_images=ims[:-1])
case = [('round', (6, 10, 102, 106, 21), RED)]
write('assets/icon.svg', f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="4 8 100 100">\n  {svg(case + mark())}\n</svg>\n')
write('android/app/src/main/res/drawable/icon_front.xml', VEC + android(mark(), .70) + '\n</vector>\n')
write('android/app/src/main/res/mipmap-anydpi-v26/icon.xml', '<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n    <background android:drawable="@color/case_red"/>\n    <foreground android:drawable="@drawable/icon_front"/>\n</adaptive-icon>\n')

# --- logo: the icon, "Crystal" and the LCD digits
def logo(dark):
    ink, ghost = ('#E4E9DC', '#3E4439') if dark else (INK, '#D9DCD3')
    font = TTFont(FONT); gs = font.getGlyphSet(); cm = font.getBestCmap(); cap = font['OS/2'].sCapHeight
    H = 40; k = H / cap; x = 118; base = 58 + H / 2; paths = []
    for ch in 'Crystal':
        g = cm[ord(ch)]; pen = SVGPathPen(gs); gs[g].draw(TransformPen(pen, (k, 0, 0, -k, x, base)))
        paths.append(f'<path d="{pen.getCommands()}" fill="{ink}"/>'); x += font['hmtx'][g][0] * k
    x += 7
    num = [('poly', p, ghost) for p in digits(x, base - H, H, False)] + [('poly', p, ink) for p in digits(x, base - H, H)]
    w = x + digits_width(H) + 4
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="4 8 {w:.0f} 100" width="{w*3:.0f}" height="300" role="img" aria-label="Crystal32">\n  {svg(case + mark())}\n  ' + '\n  '.join(paths) + '\n  ' + svg(num) + '\n</svg>\n'
write('assets/logo.svg', logo(False)); write('assets/logo-dark.svg', logo(True))

# --- splash screen: white digits to be tinted, the lit parts and the others apart
h = 300
for name, on in (('splash-on', True), ('splash-off', False)):
    im = Image.new('L', (int(digits_width(h) + 8) * 4, (h + 8) * 4), 0); d = ImageDraw.Draw(im)
    for p in digits(4, 4, h, on): d.polygon([(x * 4, y * 4) for x, y in p], fill=255)
    im = im.resize((im.width // 4, im.height // 4), Image.LANCZOS)
    Image.merge('LA', (Image.new('L', im.size, 255), im)).save(os.path.join(A, name + '.png'), optimize=True)
