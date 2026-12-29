"""Adds to uiElements0.dds: four commanders (one for each nation, normal and lit) and the icon with three gold stars.
Usage: commanders.py <unpacked uiElements0.dds> <new unpacked dds>. The commanders are made from the game's own strongest figures."""
import sys, math, numpy as np
from PIL import Image, ImageDraw, ImageFilter
S = 8; W, H = 56, 80
CRIMSON, DARKRED, GOLD, PALE, DEEP = (190, 22, 26), (92, 8, 14), (240, 178, 40), (255, 236, 150), (140, 84, 10)
raw = open(sys.argv[1], 'rb').read(); atlas = Image.frombytes('RGBA', (1024, 1024), raw[128:128 + 4194304], 'raw', 'BGRA')

def tint(im, gold=(), red=True, patches=False):
    a = np.array(im).astype(float); r, g, b = a[..., 0], a[..., 1], a[..., 2]; out = a.copy(); mx = np.maximum(r, g)
    if red:                                             # blue cloth and shields become crimson
        k = np.clip((b - mx * 1.15) / 40, 0, 1); v = np.maximum(b, 60)
        for c, f in enumerate((0.92, 0.10, 0.12)): out[..., c] = a[..., c] * (1 - k) + (v * f + np.minimum(r, g) * 0.5) * k
    yy, xx = np.mgrid[0:H, 0:W]
    for x0, y0, x1, y1 in gold:                         # steel becomes gold
        m = (xx >= x0) & (xx < x1) & (yy >= y0) & (yy < y1); l = a[..., :3].mean(-1); sat = a[..., :3].max(-1) - a[..., :3].min(-1); k = np.clip((70 - sat) / 40, 0, 1) * m
        for c, f in enumerate((1.12, 0.80, 0.26)): out[..., c] = out[..., c] * (1 - k) + np.clip(l * f + (30 if c < 2 else 0) * (l > 70), 0, 255) * k
    if patches:                                         # the dark patches of the hide
        m = (xx >= 25) & (yy >= 28); l = a[..., :3].mean(-1); sat = a[..., :3].max(-1) - a[..., :3].min(-1); k = np.clip((40 - sat) / 20, 0, 1) * np.clip((150 - l) / 40, 0, 1) * (l > 50) * m
        for c, f in enumerate((2.0, 0.25, 0.25)): out[..., c] = out[..., c] * (1 - k) + np.clip(l * f, 0, 255) * k
    return Image.fromarray(out.clip(0, 255).astype(np.uint8), 'RGBA')

class Layer:                                            # shapes in pixels of the picture, drawn eight times as large
    def __init__(s, edge): s.im = Image.new('RGBA', (W * S, H * S)); s.edge = edge
    def mask(s, f): m = Image.new('L', s.im.size); f(ImageDraw.Draw(m)); return m
    def put(s, m, top, low, line=0.8, box=None):         # filled from top to low colour, with an outline
        x0, y0, x1, y1 = box or m.getbbox(); t = (np.clip((np.arange(H * S) - y0) / max(1, y1 - y0), 0, 1))[:, None, None]
        g = np.array(top) * (1 - t) + np.array(low) * t; c = np.broadcast_to(g, (H * S, W * S, 3)).astype(np.uint8)
        if line:
            r = int(line * S); o = m.filter(ImageFilter.GaussianBlur(r * 0.6)).point(lambda v: min(255, v * 6)); s.im.alpha_composite(Image.merge('RGBA', [Image.new('L', s.im.size, k) for k in s.edge] + [o]))
        s.im.alpha_composite(Image.merge('RGBA', list(Image.fromarray(c).split()) + [m]))
    def poly(s, pts, top, low, line=0.8): s.put(s.mask(lambda d: d.polygon([(x * S, y * S) for x, y in curve(pts)], fill=255)), top, low, line)
    def sharp(s, pts, top, low, line=0.8): s.put(s.mask(lambda d: d.polygon([(x * S, y * S) for x, y in pts], fill=255)), top, low, line)
    def oval(s, x, y, rx, ry, top, low, line=0.8): s.put(s.mask(lambda d: d.ellipse([(x - rx) * S, (y - ry) * S, (x + rx) * S, (y + ry) * S], fill=255)), top, low, line)
    def stroke(s, pts, w, top, low, line=0.0): s.put(s.mask(lambda d: d.line([(x * S, y * S) for x, y in curve(pts, False)], fill=255, width=int(w * S), joint='curve')), top, low, line)
    def star(s, x, y, r, line=0.7, top=PALE, low=GOLD): s.sharp([(x + math.sin(i * math.pi / 5) * (r if i % 2 == 0 else r * 0.45), y - math.cos(i * math.pi / 5) * (r if i % 2 == 0 else r * 0.45)) for i in range(10)], top, low, line)
def curve(p, closed=True, n=8):
    m = len(p); out = []; at = (lambda i: p[i % m]) if closed else (lambda i: p[min(max(i, 0), m - 1)])
    for i in range(m if closed else m - 1):
        a, b, c, d = at(i - 1), at(i), at(i + 1), at(i + 2)
        for j in range(n):
            t = j / n; out.append(tuple((2 * b[k] + (c[k] - a[k]) * t + (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) * t * t + (3 * b[k] - a[k] - 3 * c[k] + d[k]) * t ** 3) / 2 for k in (0, 1)))
    return out if closed else out + [p[-1]]

def cape(l, pts, folds, fur=False):
    l.poly(pts, (205, 30, 32), (96, 8, 16))
    for f in folds: l.stroke(f, 0.9, (120, 10, 18), (60, 4, 10))
def roman(b, f):
    cape(b, [(13, 33), (8, 46), (4, 60), (3, 71), (9, 73), (15, 71), (22, 73), (28, 68), (28, 34)], [[(11, 44), (8, 57), (8, 71)], [(15, 58), (14, 71)]])
    dn = lambda p: [(x, y + 4.4) for x, y in p]          # a wide officer's crest instead of the small plume
    f.poly(dn([(3.5, 13), (5, 5.5), (12, 1.5), (20, 1.2), (28, 1.5), (35, 5.5), (36.5, 13), (31, 14.5), (28, 11.5), (20, 9.8), (12, 11.5), (9, 14.5)]), (255, 74, 48), (150, 10, 18))
    for i in range(9):
        a = math.radians(-68 + i * 17); f.stroke(dn([(20 + math.sin(a) * 11, 14.5 - math.cos(a) * 6), (20 + math.sin(a) * 15.5, 14.2 - math.cos(a) * 12)]), 0.7, (120, 6, 14), (110, 6, 14))
    f.poly(dn([(9, 14.6), (12, 11.2), (20, 9.6), (28, 11.2), (31, 14.6), (28, 14), (20, 12.2), (12, 14)]), PALE, GOLD, 0.5)
    f.star(35.2, 48, 4.6)
def nubian(b, f):
    cape(b, [(17, 34), (10, 48), (7, 62), (8, 71), (14, 72), (22, 70), (30, 72), (36, 68), (34, 34)], [[(12, 50), (11, 70)], [(23, 60), (22, 70)]])
    for i, (c0, c1) in enumerate(((CRIMSON, DARKRED), ((255, 250, 235), (190, 170, 140)), ((250, 190, 50), (170, 90, 10)), ((255, 60, 40), (150, 12, 16)), ((250, 190, 50), (170, 90, 10)), ((255, 250, 235), (190, 170, 140)), (CRIMSON, DARKRED))):
        a = math.radians((i - 3) * 23); L = 17 - abs(i - 3) * 1.4; x, y = 23.5, 17; ux, uy = math.sin(a), -math.cos(a); px, py = -uy, ux
        p = lambda t, w: (x + ux * L * t + px * w, y + uy * L * t + py * w)
        b.poly([p(0.1, -0.8), p(0.55, -2.4), p(0.9, -1.9), p(1.0, 0), p(0.9, 1.9), p(0.55, 2.4), p(0.1, 0.8)], c0, c1, 0.6); b.stroke([p(0.2, 0), p(0.6, 0), p(0.95, 0)], 0.5, (80, 40, 10), (80, 40, 10))
    f.poly([(13.6, 17.5), (18, 14), (23.5, 12.8), (29, 14), (33.4, 17.5), (32.6, 20.6), (28.6, 17.8), (23.5, 16.8), (18.4, 17.8), (14.4, 20.6)], PALE, (205, 130, 20), 0.6)
    f.oval(23.5, 15.4, 2.0, 2.2, (255, 90, 70), (150, 0, 10), 0.5)
    f.poly([(16.6, 33.4), (20, 35.6), (24, 36.2), (28.4, 35), (29.6, 36.6), (24.4, 39.4), (18.8, 38.4), (15.6, 35.4)], PALE, (200, 120, 16), 0.6)
    f.star(34, 48.5, 5.2)
def asian(b, f):
    cape(b, [(17, 34), (11, 46), (7, 60), (6, 71), (13, 73), (20, 71), (28, 73), (37, 70), (37, 34)], [[(13, 50), (11, 71)], [(35, 60), (34, 70)]])
    b.poly([(24.5, 14), (21, 7), (22.5, 2.2), (25.5, 0.8), (31, 2.4), (36.5, 7), (38.5, 14), (34.5, 11.5), (31, 9.5), (28, 14)], (255, 74, 48), (150, 10, 18))       # horse hair
    b.stroke([(25.5, 12), (26.5, 5), (31, 5.4), (36, 10)], 0.7, (120, 6, 14), (120, 6, 14))
    f.poly([(14.6, 5.2), (15.2, 10.4), (19, 13.8), (25, 14.8), (31, 13.8), (34.8, 10.4), (35.4, 5.2), (37.2, 11), (33.2, 16.6), (25, 18.4), (16.8, 16.6), (12.8, 11)], PALE, (214, 138, 20), 0.6)      # the crescent of a general
    f.oval(25, 16.2, 2.0, 2.0, (255, 90, 70), (150, 0, 10), 0.5); f.star(35.5, 47, 4.6)
def viking(b, f):
    cape(b, [(13, 32), (9, 44), (5, 58), (4, 70), (11, 73), (18, 70), (26, 73), (36, 69), (38, 34)], [[(11, 48), (8, 70)], [(27, 62), (26, 71)]])
    for x, y, r in ((13, 34, 3.4), (15.4, 38, 3.2), (12, 38.6, 3.0)): b.oval(x, y, r, r, (170, 130, 86), (92, 60, 32), 0.6)      # a collar of fur
    f.sharp([(13.6, 17.4), (13.2, 9.4), (17.2, 12.8), (19.6, 7), (22.6, 11.6), (24.6, 4.8), (26.8, 11.6), (29.6, 7), (32, 12.8), (35.8, 9.4), (35.4, 17.4), (29.6, 15.4), (24.5, 14.8), (19.4, 15.4)], PALE, (214, 138, 20), 0.6)
    for x, y in ((24.5, 12.8), (18, 14.2), (31, 14.2)): f.oval(x, y, 1.2, 1.3, (255, 90, 70), (150, 0, 10), 0.3)
    f.star(36.2, 42.4, 5.4)

ROWS = [(roman, 128, dict(gold=[(27, 18, 46, 72)])), (nubian, 296, dict(patches=True)), (asian, 464, dict(gold=[(12, 8, 38, 28), (24, 30, 46, 60)])), (viking, 872, dict(gold=[(14, 8, 34, 21), (21, 24, 48, 60)]))]
def commander(n, lit):
    fn, x, opt = ROWS[n]; src = atlas.crop((x, 600 if lit else 512, x + W, (600 if lit else 512) + H)); edge = (150, 52, 12) if lit else (18, 10, 8)
    base = tint(src, **opt); b, f = Layer(edge), Layer(edge)
    if n == 0: a = np.array(base); a[:17, :, 3] = 0; base = Image.fromarray(a)                                       # the old plume goes
    if n == 1: a = np.array(base); a[:14, 8:33, 3] = 0; base = Image.fromarray(a)
    fn(b, f); small = lambda l: Image.fromarray(np.dstack([(lambda q: np.where(q[..., 3:] > 0, q[..., :3] * 255 / np.maximum(q[..., 3:], 1), 0))(np.array(premul(l.im).resize((W, H), Image.BOX)).astype(float)).clip(0, 255), np.array(l.im.resize((W, H), Image.BOX))[..., 3]]).astype(np.uint8), 'RGBA')
    out = small(b); out.alpha_composite(base); out.alpha_composite(small(f)); return out
def premul(im): a = np.array(im).astype(float); a[..., :3] *= a[..., 3:] / 255; return Image.fromarray(a.astype(np.uint8), 'RGBA')

def icon(sy):                                           # the frame of the game's own icon, chevrons kept away, three gold stars
    a = np.array(atlas.crop((520, sy, 568, sy + 48))).astype(float); lo, hi = (3, 39) if sy == 8 else (5, 37)
    top, low = np.median(a[lo, lo:hi, :3], 0), np.median(a[hi - 2, lo:hi, :3], 0)
    for y in range(lo, hi): a[y, lo:hi, :3] = top + (low - top) * (y - lo) / (hi - 1 - lo)
    if sy != 8:
        for x in (3, 4, 37, 38): a[6:36, x, :3] = np.median(a[6:36, x, :3], 0)      # what was left of the chevron at the lit edge
    im = Image.fromarray(a.astype(np.uint8), 'RGBA'); l = Layer((6, 8, 12)); glow = Layer((0, 0, 0)); T = ((21, 14.2, 11), (9.4, 20.4, 7), (32.6, 20.4, 7))
    chev = [(5, 26.6), (21, 34.2), (37, 26.6), (37, 31), (21, 38.4), (5, 31)]
    for x, y, r in T: glow.star(x, y, r * 1.12, 0, (90, 215, 225), (90, 215, 225))
    glow.sharp(chev, (60, 170, 190), (60, 170, 190), 0)
    l.im.alpha_composite(glow.im.filter(ImageFilter.GaussianBlur(1.5 * S)))
    l.sharp(chev, (196, 246, 255), (84, 190, 210), 0); l.sharp([(6.3, 28.6), (21, 35.6), (35.7, 28.6), (35.7, 30.2), (21, 37), (6.3, 30.2)], (4, 6, 10), (4, 6, 10), 0)
    for x, y, r in T[1:] + T[:1]:
        l.star(x, y, r, 1.0, (255, 236, 110), (255, 170, 24))
        for i in range(5):                              # cut like a gem: one half of each point lies in shadow
            a0 = i * 2 * math.pi / 5; p = lambda k, q: (x + math.sin(k) * q, y - math.cos(k) * q); l.sharp([(x, y), p(a0, r * .97), p(a0 + math.pi / 5, r * .44)], (236, 148, 18), (190, 92, 6), 0)
        l.stroke([(x - r * .12, y - r * .72), (x - r * .32, y - r * .28)], 0.7, (255, 252, 220), (255, 252, 220))
    s = np.array(premul(l.im).resize((W, H), Image.BOX)).astype(float)[:48, :48]; m = np.zeros((48, 48)); m[lo:hi, lo:hi] = 1; s *= m[..., None]
    o = np.array(im).astype(float); o[..., :3] = o[..., :3] * (1 - s[..., 3:] / 255) + s[..., :3]; return Image.fromarray(o.clip(0, 255).astype(np.uint8), 'RGBA')

PLACE = [(870 + n * 0, 0) for n in range(4)]             # filled below: x by nation, y normal and lit
PLACE = {(n, lit): (896 + (n % 2) * 60, 8 + (n // 2) * 176 + lit * 88) for n in range(4) for lit in (0, 1)}
new = atlas.copy()
for (n, lit), (x, y) in PLACE.items():
    assert np.array(atlas.crop((x, y, x + W, y + H)))[..., 3].max() == 0; new.paste(commander(n, lit), (x, y))
for y in (8, 56): new.paste(icon(y), (748, y))
if len(sys.argv) > 2: open(sys.argv[2], 'wb').write(raw[:128] + new.tobytes('raw', 'BGRA') + raw[128 + 4194304:])
