"""Adds the clock pictures with 4 to 7 to uiGame.dds (rows y = 768 to 1023). The rest of the picture stays byte for byte the same."""
import io, numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
from dds import dxt5
def font(size):
    for f in ('georgiab.ttf', 'timesbd.ttf', 'arialbd.ttf'):
        try: return ImageFont.truetype(f, size)
        except OSError: pass
    return ImageFont.load_default(size)
def build(dds):
    im = np.array(Image.open(io.BytesIO(dds)).convert('RGBA')).astype(np.float32); S = 16; F = font(15 * S)
    frame = lambda row, i: im[640 + 64 * row:704 + 64 * row, 64 * i:64 * i + 64].copy()
    x0, x1, y0, y1 = 37, 44, 19, 32
    clean = np.stack([frame(r, i)[..., :3] for r in (0, 1) for i in range(6)]).max(0)      # the face without its digit: the brightest of 12 pictures
    box = np.zeros((64, 64), bool); box[y0:y1, x0:x1] = True; bad = box & (clean.mean(2) < 205)
    for _ in range(40):                                    # what is still dark is filled from its neighbours
        if not bad.any(): break
        good = (~bad).astype(np.float32); add = np.zeros_like(clean); n = np.zeros((64, 64), np.float32)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)): g = np.roll(good, (dy, dx), (0, 1)); add += np.roll(clean, (dy, dx), (0, 1)) * g[..., None]; n += g
        now = bad & (n > 0); clean[now] = add[now] / n[now][:, None]; bad &= ~now
    def small(m): return np.array(m.resize((64, 64), Image.BOX), np.float32)[..., None] / 255
    def digit(d, dx, dy):
        c = Image.new('L', (64 * S, 64 * S)); g = ImageDraw.Draw(c); b = g.textbbox((0, 0), d, font=F)
        g.text((41.4 * S - (b[0] + b[2]) / 2 + dx * S, 25.6 * S - (b[1] + b[3]) / 2 + dy * S), d, font=F, fill=255); return small(c)
    data = bytearray(dds); brown, light = np.array([132, 88, 46], np.float32), np.array([255, 240, 205], np.float32)
    for row, d in ((2, '4'), (3, '5'), (4, '6'), (5, '7')):
        for i in range(6):
            f = frame(1, i); old = f.copy(); rgb = f[..., :3]; rgb[box] = clean[box]
            a = (0, 45, 135)[i] if i < 3 else 0            # the clock hand that ran under the digit
            if a:
                l = Image.new('L', (64 * S, 64 * S)); r = np.radians(a); ImageDraw.Draw(l).line([(36.5 * S, 25.5 * S), ((36.5 + 6 * np.sin(r)) * S, (25.5 - 6 * np.cos(r)) * S)], fill=170, width=S)
                m = small(l) * box[..., None]; rgb[:] = rgb * (1 - m) + np.array([90, 60, 34]) * m
            hi, dg = digit(d, .7, .7) * .45, digit(d, 0, 0); rgb[:] = rgb * (1 - hi) + light * hi; rgb[:] = rgb * (1 - dg) + brown * dg
            new = f.round().clip(0, 255).astype(np.uint8); old = old.astype(np.uint8)
            for y in range(0, 64, 4):
                for x in range(0, 64, 4):
                    at = lambda top: 128 + (((top + y) // 4) * 256 + (64 * i + x) // 4) * 16
                    same = np.array_equal(new[y:y+4, x:x+4], old[y:y+4, x:x+4])
                    p = at(640 + 64 * row)
                    data[p:p + 16] = dds[at(704):at(704) + 16] if same else dxt5(new[y:y+4, x:x+4])
    return bytes(data)
