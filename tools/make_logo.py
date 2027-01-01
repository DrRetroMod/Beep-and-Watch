#!/usr/bin/env python3
"""Draws the logo, the app icons and the sound of the start screen from one set of shapes: a button that beeps.
Run from anywhere after changing the design: python3 tools/make_logo.py (needs Pillow; the icns needs a Mac)."""
import json, math, os, struct, subprocess, tempfile
from PIL import Image, ImageDraw

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
A = os.path.join(ROOT, 'assets')
RED, SHINE, INK, LCD, GHOST = '#BE2430', '#DE5C62', '#20231C', '#C4CBB8', '#B4BCA7'
NIGHT, PALE, DIM = '#1B1E19', '#E4E9DC', '#2C3129'
FAINT = '#414838'                                  # the arc that is not lit, on dark icons

# On a field of 1024 x 1024, as in app/splash.cpp
X, Y = 300, 724                                    # the middle of the button
ARCS = ((290, 0), (450, 1), (610, 2))              # radius; the last one is a segment that is not lit
WIDTH, RING, CAP = 86, 168, 128
MIDDLE, REACH = (500, 530), 490                    # the smallest circle around it all
SMALL_MIDDLE, SMALL = (462, 562), 661              # without the last arc: the middle, and how large the square is

# In the icons the mark is balanced by eye: the last arc is so faint that the button would pull it down to the left if it were
# centred by its edges
ICON_MIDDLE, ICON = (498, 526), .86                # what goes to the middle of the icon, and the size there

def arc(r, a0, a1):
    """A piece of ring, as a polygon."""
    pts = [math.radians(a0 + (a1 - a0) * i / 40) for i in range(41)]
    return [(X + (r + WIDTH / 2) * math.cos(a), Y + (r + WIDTH / 2) * math.sin(a)) for a in pts] + [(X + (r - WIDTH / 2) * math.cos(a), Y + (r - WIDTH / 2) * math.sin(a)) for a in reversed(pts)]

def arcs(which): return [('arc', (r, a + 2.5, a + 41.5), None) for r, i in ARCS if i in which for a in (-90, -44)]

def mark(ink=INK, ghost=GHOST):
    """(kind, geometry, colour); without `ghost` the arc that is not lit is left out."""
    s = [(k, g, ink) for k, g, _ in arcs((0, 1))] + ([(k, g, ghost) for k, g, _ in arcs((2,))] if ghost else [])
    return s + [('circle', (X, Y, RING), ink), ('circle', (X, Y, CAP), RED), ('circle', (X - 34, Y - 38, 38), SHINE)]

def paint(im, shapes, k, ox=0, oy=0):
    d = ImageDraw.Draw(im)
    for kind, g, c in shapes:
        if kind == 'circle': d.ellipse([ox + (g[0] - g[2]) * k, oy + (g[1] - g[2]) * k, ox + (g[0] + g[2]) * k, oy + (g[1] + g[2]) * k], fill=c)
        else: d.polygon([(ox + x * k, oy + y * k) for x, y in arc(*g)], fill=c)

num = lambda v: ('%.2f' % v).rstrip('0').rstrip('.')

def path(kind, g, k, ox, oy):
    """An SVG path, which Android's vectors read too."""
    P = lambda x, y: f'{num(ox + x * k)},{num(oy + y * k)}'
    if kind == 'circle': r = num(g[2] * k); return f'M{P(g[0] - g[2], g[1])}a{r},{r} 0 1 0 {num(2 * g[2] * k)},0a{r},{r} 0 1 0 -{num(2 * g[2] * k)},0z'
    r, a0, a1 = g; p = arc(r, a0, a1); n = len(p) // 2; R, S = num((r + WIDTH / 2) * k), num((r - WIDTH / 2) * k)
    return f'M{P(*p[0])}A{R},{R} 0 0 1 {P(*p[n - 1])}L{P(*p[n])}A{S},{S} 0 0 0 {P(*p[-1])}z'

def svg(shapes, k=1, ox=0, oy=0): return '\n  '.join(f'<path d="{path(kind, g, k, ox, oy)}" fill="{c}"/>' for kind, g, c in shapes)

def vector(shapes):
    """For Android, which shows the middle 72 of the 108 units and cuts them as each device likes."""
    k = ICON * 72 / 1024
    out = ''
    for kind, g, c in shapes:
        alpha = ''
        if isinstance(c, tuple): c, a = c; alpha = f' android:fillAlpha="{a}"'
        out += f'    <path android:fillColor="{c}"{alpha} android:pathData="{path(kind, g, k, 54 - ICON_MIDDLE[0] * k, 54 - ICON_MIDDLE[1] * k)}"/>\n'
    return '<vector xmlns:android="http://schemas.android.com/apk/res/android" android:width="108dp" android:height="108dp" android:viewportWidth="108" android:viewportHeight="108">\n' + out + '</vector>\n'

def app_icon(n, inset, radius, dark=False):
    """The mark on a piece of LCD. `inset`: empty edge, as macOS wants; both as fractions of the size."""
    S = 4 if n < 512 else 2; N = n * S
    im = Image.new('RGBA', (N, N), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    i = inset * N; w = N - 2 * i
    d.rounded_rectangle([i, i, N - i, N - i], radius * w, fill=NIGHT if dark else LCD)
    if n <= 48: k = w * .80 / SMALL; paint(im, mark(ghost=None), k, N / 2 - SMALL_MIDDLE[0] * k, N / 2 - SMALL_MIDDLE[1] * k) # the faint arc would only blur
    else: k = ICON * w / 1024; paint(im, mark(PALE, FAINT) if dark else mark(), k, N / 2 - ICON_MIDDLE[0] * k, N / 2 - ICON_MIDDLE[1] * k)
    return im.resize((n, n), Image.LANCZOS)

def ios_icon():
    """For iPhone, iPad and Mac, in the format of Apple's Icon Composer: a colour behind, and the mark on it for light, dark and
    for icons in one colour. As a plain picture iOS would put glass edges on the mark; here that can be turned off."""
    k = ICON; x, y = 512 - ICON_MIDDLE[0] * k, 512 - ICON_MIDDLE[1] * k; out = 'assets/AppIcon.icon/'
    grey = [(kind, g, {INK: '#FFFFFF', GHOST: '#707070', RED: '#686868', SHINE: '#C0C0C0'}[c]) for kind, g, c in mark()]
    for name, shapes in (('light', mark()), ('dark', mark(PALE, FAINT)), ('tinted', grey)):
        write(out + f'Assets/{name}.svg', f'<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024" viewBox="0 0 1024 1024">\n  {svg(shapes, k, x, y)}\n</svg>\n')
    colour = lambda h: {'solid': 'srgb:' + ','.join('%.5f' % (int(h[i:i + 2], 16) / 255) for i in (1, 3, 5)) + ',1.00000'}
    layer = {'glass': False, 'name': 'mark', 'image-name-specializations': [{'value': 'light.svg'}] + [{'appearance': n, 'value': n + '.svg'} for n in ('dark', 'tinted')]}
    write(out + 'icon.json', json.dumps({
        'fill-specializations': [{'value': colour(LCD)}, {'appearance': 'dark', 'value': colour(NIGHT)}],
        'groups': [{'layers': [layer], 'shadow': {'kind': 'none', 'opacity': 0}, 'specular': False, 'translucency': {'enabled': False, 'value': 0}}],
        'supported-platforms': {'squares': ['iOS', 'macOS']}}, indent=2) + '\n')
    im = Image.new('RGB', (2048, 2048), LCD); paint(im, mark(), 2 * k, 2 * x, 2 * y)
    im.resize((512, 512), Image.LANCZOS).save(os.path.join(ROOT, 'altstore', 'icon.png'), optimize=True)

def write(path_, text):
    path_ = os.path.join(ROOT, path_); os.makedirs(os.path.dirname(path_), exist_ok=True)
    open(path_, 'w').write(text)

# --- the name, as outlines
class Font:
    """Just enough of a TrueType file for plain letters."""
    def __init__(self, name):
        d = self.d = open(name, 'rb').read()
        self.t = {d[12 + 16 * i:16 + 16 * i].decode(): struct.unpack('>I', d[20 + 16 * i:24 + 16 * i])[0] for i in range(struct.unpack('>H', d[4:6])[0])}
        self.long = self.u('h', self.t['head'] + 50); self.wide = self.u('H', self.t['hhea'] + 34); self.cap = self.u('h', self.t['OS/2'] + 88)
        c = self.t['cmap']
        self.map = next(c + self.u('I', c + 8 + 8 * i) for i in range(self.u('H', c + 2)) if self.u('H', c + self.u('I', c + 8 + 8 * i)) == 4)
    def u(self, f, at, n=1): r = struct.unpack_from('>%d%s' % (n, f), self.d, at); return r[0] if n == 1 else r
    def glyph(self, ch):
        m, c = self.map, ord(ch); n = self.u('H', m + 6) // 2
        end, start, delta, off = (self.u('H', m + 14 + k * 2 * n + (2 if k else 0), n) for k in range(4))
        i = next(i for i in range(n) if end[i] >= c)
        if not off[i]: return (c + delta[i]) & 0xffff
        g = self.u('H', m + 16 + 6 * n + 2 * i + off[i] + 2 * (c - start[i])); return (g + delta[i]) & 0xffff
    def advance(self, g): return self.u('H', self.t['hmtx'] + 4 * min(g, self.wide - 1))
    def outline(self, g, k, x, y):
        l = self.t['loca']; a = self.t['glyf'] + (self.u('I', l + 4 * g) if self.long else 2 * self.u('H', l + 2 * g))
        n = self.u('h', a); assert n > 0, 'made of other letters'
        ends = [self.u('H', a + 10 + 2 * i) for i in range(n)]; p = a + 10 + 2 * n; p += 2 + self.u('H', p); flags = []
        while len(flags) <= ends[-1]:
            f = self.d[p]; p += 1; r = 1
            if f & 8: r += self.d[p]; p += 1
            flags += [f] * r
        def along(short, same):
            nonlocal p
            v, out = 0, []
            for f in flags:
                if f & short: v += self.d[p] if f & same else -self.d[p]; p += 1
                elif not f & same: v += self.u('h', p); p += 2
                out.append(v)
            return out
        xs = along(2, 16); ys = along(4, 32); s = ''; first = 0
        P = lambda q: f'{num(x + q[0] * k)},{num(y - q[1] * k)}'
        for e in ends:
            c = [(xs[i], ys[i], flags[i] & 1) for i in range(first, e + 1)]; first = e + 1; full = []
            for i, q in enumerate(c): # between two points off the curve lies one on it
                b = c[i - 1]
                if not q[2] and not b[2]: full.append(((q[0] + b[0]) / 2, (q[1] + b[1]) / 2, 1))
                full.append(q)
            i = next(i for i, q in enumerate(full) if q[2]); full = full[i:] + full[:i] + [full[i]]
            s += 'M' + P(full[0]); i = 1
            while i < len(full):
                if full[i][2]: s += 'L' + P(full[i]); i += 1
                else: s += 'Q' + P(full[i]) + ' ' + P(full[i + 1]); i += 2
            s += 'z'
        return s

def logo(dark):
    f = Font(os.path.join(A, 'Barlow-SemiBold.ttf')); H = 40; k = H / f.cap; x = 124 if not dark else 104; base = 50 + H / 2; text = ''
    for a, b in zip('Beep & Watch', 'eep & Watch '):
        if a != ' ': text += f.outline(f.glyph(a), k, x, base)
        x += (f.advance(f.glyph(a)) - (30 if a + b == 'Wa' else 0)) * k
    if dark: m = .0977; case = svg(mark(PALE, DIM), m, 50 - MIDDLE[0] * m - 2, 50 - MIDDLE[1] * m)
    else: case = f'<rect width="100" height="100" rx="22" fill="{LCD}"/>\n  ' + svg(mark(), ICON * 100 / 1024, 50 - ICON_MIDDLE[0] * ICON * 100 / 1024, 50 - ICON_MIDDLE[1] * ICON * 100 / 1024)
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {x + 2:.0f} 100" width="{(x + 2) * 3:.0f}" height="300" role="img" aria-label="Beep &amp; Watch">\n  {case}\n  <path d="{text}" fill="{PALE if dark else INK}"/>\n</svg>\n'

if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as t:
        s = os.path.join(t, 'icon.iconset'); os.mkdir(s)
        for p in (16, 32, 128, 256, 512):
            for m in (1, 2): app_icon(p * m, .0977, .2245).save(f'{s}/icon_{p}x{p}{"@2x" if m == 2 else ""}.png')
        try: subprocess.check_call(['iconutil', '-c', 'icns', s, '-o', os.path.join(A, 'icon.icns')])
        except FileNotFoundError: print('no iconutil here: icon.icns left as it was')
    app_icon(512, .02, .22).save(os.path.join(A, 'icon.png'), optimize=True)
    app_icon(512, .02, .22, True).save(os.path.join(A, 'icon-dark.png'), optimize=True)
    sizes = [16, 24, 32, 48, 64, 128, 256]
    ims = [app_icon(n, .02, .2) for n in sizes]
    ims[-1].save(os.path.join(A, 'icon.ico'), sizes=[(n, n) for n in sizes], append_images=ims[:-1])
    ios_icon()
    write('assets/icon.svg', f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024">\n  <rect width="1024" height="1024" rx="230" fill="{LCD}"/>\n  {svg(mark(), ICON, 512 - ICON_MIDDLE[0] * ICON, 512 - ICON_MIDDLE[1] * ICON)}\n</svg>\n')
    write('assets/logo.svg', logo(False)); write('assets/logo-dark.svg', logo(True))
    res = 'android/app/src/main/res/'
    write(res + 'drawable/icon_front.xml', vector(mark()))
    write(res + 'drawable-night/icon_front.xml', vector(mark(PALE, FAINT))) # with icon_back in values-night
    # One colour, for icons in the colours of the user's theme
    plain = [(k, g, '#FFFFFF') for k, g, _ in arcs((0, 1))] + [(k, g, ('#FFFFFF', .35)) for k, g, _ in arcs((2,))] + [('circle', (X, Y, CAP - 8), '#FFFFFF')]
    k = ICON * 72 / 1024; ring = ''.join(path('circle', (X, Y, r), k, 54 - ICON_MIDDLE[0] * k, 54 - ICON_MIDDLE[1] * k) for r in (RING, CAP + 14))
    write(res + 'drawable/icon_plain.xml', vector(plain).replace('</vector>', f'    <path android:fillColor="#FFFFFF" android:fillType="evenOdd" android:pathData="{ring}"/>\n</vector>'))
    write(res + 'mipmap-anydpi-v26/icon.xml', '<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n    <background android:drawable="@color/icon_back"/>\n    <foreground android:drawable="@drawable/icon_front"/>\n    <monochrome android:drawable="@drawable/icon_plain"/>\n</adaptive-icon>\n')
    # In the app: the arcs in white, to be coloured. All of them, one by one, and for small sizes the two that are lit
    for name, which, n, k, ox, oy in (('arc-1', (0,), 512, .5, 0, 0), ('arc-2', (1,), 512, .5, 0, 0), ('arc-3', (2,), 512, .5, 0, 0), ('arcs-small', (0, 1), 96, 96 / SMALL, 48 - SMALL_MIDDLE[0] * 96 / SMALL, 48 - SMALL_MIDDLE[1] * 96 / SMALL)):
        im = Image.new('L', (n * 4, n * 4), 0); d = ImageDraw.Draw(im)
        for _, g, _ in arcs(which): d.polygon([((ox + x * k) * 4, (oy + y * k) * 4) for x, y in arc(*g)], fill=255)
        im = im.resize((n, n), Image.LANCZOS)
        Image.merge('LA', (Image.new('L', im.size, 255), im)).save(os.path.join(A, name + '.png'), optimize=True)
