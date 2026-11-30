# Draws the plugin's own hats into data/hats/: python tools/draw-hats.py
#
# A hat is drawn smooth, at 4x, and brought down: finer than any pet's pixels, so it is scaled to
# fit each one (the plugin and the editor scale it smoothly). For a pet facing right, cel shaded,
# with a dark outline like the pets'.
import math
import os
from PIL import Image, ImageChops, ImageDraw, ImageFilter

SS = 4             # drawn at this many times the size, then brought down
INK = (47, 36, 40, 255)
T = 6.5            # the outline, in the picture's pixels


class Canvas:
    def __init__(self, w, h, margin=11):
        self.w, self.h, self.m = w, h, margin
        self.img = Image.new('RGBA', (w * SS, h * SS), (0, 0, 0, 0))

    def mask(self):
        return Image.new('L', self.img.size, 0)

    def poly(self, pts):
        m = self.mask()
        ImageDraw.Draw(m).polygon([((x + self.m) * SS, (y + self.m) * SS) for x, y in pts], fill=255)
        return m

    def circles(self, cs):
        m = self.mask()
        d = ImageDraw.Draw(m)
        for x, y, r in cs:
            x, y = x + self.m, y + self.m
            d.ellipse(((x - r) * SS, (y - r) * SS, (x + r) * SS, (y + r) * SS), fill=255)
        return m

    def paint(self, m, col):
        self.img.paste(Image.new('RGBA', self.img.size, col), (0, 0), m)

    def part(self, m, col, shade=(), light=()):
        """one piece: its outline, its colour, then its shading (masks, kept inside it)"""
        self.paint(grow(m, T), INK)
        self.paint(m, col)
        for sm, sc in [*shade, *light]:
            self.paint(ImageChops.multiply(m, sm), sc)

    def save(self, path):
        out = self.img.resize((self.w, self.h), Image.LANCZOS)
        out = out.crop(out.getbbox())
        out.save(path)
        print(path, out.size)


def bez(p0, p1, p2, p3, n=40):
    pts = []
    for i in range(n + 1):
        t = i / n
        a, b, c, d = (1 - t) ** 3, 3 * (1 - t) ** 2 * t, 3 * (1 - t) * t * t, t ** 3
        pts.append((a * p0[0] + b * p1[0] + c * p2[0] + d * p3[0], a * p0[1] + b * p1[1] + c * p2[1] + d * p3[1]))
    return pts


def grow(m, r):   # a round dilation, r in the picture's pixels
    square = m.filter(ImageFilter.MaxFilter(int(round(r * 0.7 * SS)) * 2 + 1))
    soft = m.filter(ImageFilter.GaussianBlur(r * SS * 0.5)).point(lambda v: 255 if v > 40 else 0)
    return ImageChops.lighter(square, soft)


def shift(m, dx, dy):
    return ImageChops.offset(m, int(dx * SS), int(dy * SS))


def christmas(path):
    RED, RED_D, RED_L = (214, 38, 58, 255), (152, 22, 44, 255), (243, 98, 100, 255)
    FUR, FUR_D = (248, 245, 240, 255), (212, 206, 214, 255)
    c = Canvas(150, 156)

    # the cone: wide at the brim, leaning back, its tip flopping over behind
    edge = (bez((110, 96), (108, 56), (96, 20), (66, 13)) + bez((66, 13), (42, 8), (24, 20), (17, 46))[1:] +
            bez((17, 46), (26, 36), (38, 36), (46, 44))[1:] + bez((46, 44), (38, 62), (26, 80), (20, 96))[1:])
    cone = c.poly(edge + [(20, 100), (110, 100)])
    back = ImageChops.subtract(cone, shift(cone, 15, 3))   # the back of it in shadow
    front = ImageChops.multiply(ImageChops.subtract(cone, shift(cone, -7, 0)), c.poly([(70, -20), (140, -20), (140, 84), (96, 84)]))
    c.part(cone, RED, shade=[(back, RED_D)], light=[(front, RED_L)])

    # the fur brim: a soft, bumpy band that curves down round the head, so its ends hang over the
    # sides and the middle sits on top (the fit puts the middle of its bottom on the skull)
    fur = []
    for i in range(11):
        x = 12 + i * 10.4
        bow = 14 * ((x - 64) / 52) ** 2
        fur += [(x, 92 + bow + (1.2 if i % 2 else 0), 9.5), (x, 103 + bow - (1 if i % 2 else 0), 9.5)]
    brim = c.circles(fur)
    c.part(brim, FUR, shade=[(ImageChops.subtract(brim, shift(brim, 0, -7)), FUR_D)])

    # the pompom, hanging off the tip
    pom = c.circles([(15, 56, 12.5)] + [(15 + 11.5 * math.cos(a * math.pi / 4 + 0.3), 56 + 11.5 * math.sin(a * math.pi / 4 + 0.3), 4.2) for a in range(8)])
    c.part(pom, FUR, shade=[(ImageChops.subtract(pom, shift(pom, 5, -5)), FUR_D)])
    c.save(path)


if __name__ == '__main__':
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'data', 'hats')
    christmas(os.path.normpath(os.path.join(out, 'christmas.png')))
