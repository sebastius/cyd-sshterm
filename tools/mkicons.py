#!/usr/bin/env python3
"""Draw the menu icons and write src/icons.h.

Each icon is drawn on a 24-unit grid at 8x size, scaled down to 24 and 16 pixels, and stored
as 4-bit coverage (two pixels per byte), so the firmware can blend it in any theme colour.
"""
import math, os
from PIL import Image, ImageDraw, ImageFont

SS = 8                     # supersampling
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"


class Pen:
    def __init__(self, d, k):
        self.d, self.k = d, k

    def p(self, x, y): return (x * self.k, y * self.k)

    def line(self, pts, w=2):
        pts = [self.p(*q) for q in pts]
        self.d.line(pts, fill=255, width=round(w * self.k), joint="curve")
        for q in (pts[0], pts[-1]):            # round caps
            r = w * self.k / 2
            self.d.ellipse((q[0] - r, q[1] - r, q[0] + r, q[1] + r), fill=255)

    def circle(self, cx, cy, r, w=2, fill=False):
        b = (*self.p(cx - r, cy - r), *self.p(cx + r, cy + r))
        if fill: self.d.ellipse(b, fill=255)
        else: self.d.ellipse(b, outline=255, width=round(w * self.k))

    def arc(self, cx, cy, r, a0, a1, w=2):
        b = (*self.p(cx - r, cy - r), *self.p(cx + r, cy + r))
        self.d.arc(b, a0, a1, fill=255, width=round(w * self.k))
        for a in (a0, a1):                     # round caps
            x, y = cx + r * math.cos(math.radians(a)) - 0, cy + r * math.sin(math.radians(a))
            x -= (w / 2) * math.cos(math.radians(a)); y -= (w / 2) * math.sin(math.radians(a))
            self.circle(x, y, w / 2, fill=True)

    def rect(self, x0, y0, x1, y1, w=2, fill=False, r=2):
        b = (*self.p(x0, y0), *self.p(x1, y1))
        if fill: self.d.rounded_rectangle(b, radius=r * self.k, fill=255)
        else: self.d.rounded_rectangle(b, radius=r * self.k, outline=255, width=round(w * self.k))

    def poly(self, pts, fill=255):
        self.d.polygon([self.p(*q) for q in pts], fill=fill)

    def hole(self, cx, cy, r):                 # punch out a filled circle
        self.d.ellipse((*self.p(cx - r, cy - r), *self.p(cx + r, cy + r)), fill=0)

    def text(self, s, cx, cy, size):
        f = ImageFont.truetype(FONT, round(size * self.k))
        self.d.text(self.p(cx, cy), s, font=f, fill=255, anchor="mm")


def gear(P):
    P.circle(12, 12, 7, fill=True)
    for i in range(8):                         # teeth: rotated rectangles
        a = math.radians(i * 45)
        c, s_ = math.cos(a), math.sin(a)
        pts = [(-1.9, 6), (1.9, 6), (1.6, 10.2), (-1.6, 10.2)]
        P.poly([(12 + x * c - y * s_, 12 + x * s_ + y * c) for x, y in pts])
    P.hole(12, 12, 3.2)


def lock(P):
    P.rect(5, 11, 19, 21, fill=True)
    pts = [(12 + 4.3 * math.cos(math.radians(a)), 11 + 4.3 * math.sin(math.radians(a))) for a in range(180, 361, 10)]
    P.line([(7.7, 11.5)] + pts + [(16.3, 11.5)], 2.2)


def rays(P, cx, cy, r0, r1, n, w=2, start=0):
    for i in range(n):
        a = math.radians(start + i * 360 / n)
        P.line([(cx + r0 * math.cos(a), cy + r0 * math.sin(a)), (cx + r1 * math.cos(a), cy + r1 * math.sin(a))], w)


ICONS = {
    "gear":    gear,
    "display": lambda P: (P.rect(2.5, 4, 21.5, 16.5), P.line([(12, 17), (12, 19.5)]), P.line([(7.5, 20.5), (16.5, 20.5)])),
    "wifi":    lambda P: (P.arc(12, 19, 14, 228, 312), P.arc(12, 19, 9, 228, 312), P.arc(12, 19, 4.2, 228, 312),
                          P.circle(12, 19, 1.8, fill=True)),
    "term":    lambda P: (P.rect(2, 4, 22, 20), P.line([(6.5, 9), (10, 12), (6.5, 15)]), P.line([(12, 15.5), (17, 15.5)])),
    "key":     lambda P: (P.circle(7.5, 12, 4.5), P.line([(12, 12), (21, 12)]), P.line([(17.5, 12), (17.5, 15.5)]),
                          P.line([(20.5, 12), (20.5, 16)])),
    "refresh": lambda P: (P.arc(12, 12, 7.5, 330, 270, 2.2), P.poly([(12.5, 0.8), (17.5, 4.5), (12.5, 8.2)])),
    "close":   lambda P: (P.line([(6, 6), (18, 18)], 2.4), P.line([(18, 6), (6, 18)], 2.4)),
    "back":    lambda P: (P.line([(5, 12), (19, 12)], 2.4), P.line([(11, 6), (5, 12), (11, 18)], 2.4)),
    "check":   lambda P: P.line([(4.5, 12.5), (9.5, 17.5), (19.5, 6.5)], 2.6),
    "sun":     lambda P: (P.circle(12, 12, 4.2, 2), rays(P, 12, 12, 7.5, 10, 8, 2)),
    "bulb":    lambda P: (P.arc(12, 10, 6.5, 140, 400, 2), P.line([(9, 15), (9, 17.5), (15, 17.5), (15, 15)]),
                          P.line([(10, 20.5), (14, 20.5)])),
    "font":    lambda P: P.text("Aa", 12, 13, 15),
    "theme":   lambda P: (P.circle(12, 12, 9.5, 2), P.circle(8, 9, 1.8, fill=True), P.circle(12.5, 7, 1.8, fill=True),
                          P.circle(16.5, 10, 1.8, fill=True), P.circle(14, 15.5, 2.4, fill=True)),
    "swatch":  lambda P: (P.rect(3, 3, 11, 11, fill=True, r=1.5), P.rect(13, 3, 21, 11, r=1.5),
                          P.rect(3, 13, 11, 21, r=1.5), P.rect(13, 13, 21, 21, fill=True, r=1.5)),
    "search":  lambda P: (P.circle(10, 10, 6, 2.2), P.line([(14.5, 14.5), (20, 20)], 3)),
    "trash":   lambda P: (P.line([(4.5, 6.5), (19.5, 6.5)]), P.line([(9.5, 6.5), (10, 3.5), (14, 3.5), (14.5, 6.5)]),
                          P.line([(6.5, 6.5), (7.5, 20.5), (16.5, 20.5), (17.5, 6.5)]),
                          P.line([(10.5, 10), (10.5, 17)], 1.6), P.line([(13.5, 10), (13.5, 17)], 1.6)),
    "send":    lambda P: (P.line([(4.5, 14), (4.5, 20), (19.5, 20), (19.5, 14)]), P.line([(12, 15), (12, 4)]),
                          P.line([(7.5, 8.5), (12, 4), (16.5, 8.5)])),
    "plus":    lambda P: (P.line([(12, 5), (12, 19)], 2.6), P.line([(5, 12), (19, 12)], 2.6)),
    "lock":    lock,
    "warn":    lambda P: (P.line([(12, 3.5), (21.5, 20), (2.5, 20), (12, 3.5)], 2),
                          P.line([(12, 9.5), (12, 14)], 2.2), P.circle(12, 17, 1.4, fill=True)),
    "globe":   lambda P: (P.circle(12, 12, 9, 2),
                          P.d.ellipse((*P.p(7.5, 3), *P.p(16.5, 21)), outline=255, width=round(2 * P.k)),
                          P.line([(3.5, 12), (20.5, 12)], 2)),
    "power":   lambda P: (P.arc(12, 13, 7.5, 300, 600, 2.2), P.line([(12, 3.5), (12, 11)], 2.2)),
}


def render(fn, size):
    big = Image.new("L", (24 * SS, 24 * SS), 0)
    fn(Pen(ImageDraw.Draw(big), SS))
    small = big.resize((size, size), Image.Resampling.BOX)
    return [round(v * 15 / 255) for v in small.get_flattened_data()]


def main():
    out = ["// Menu icons: 4-bit coverage, two pixels per byte (high nibble first). Made by tools/mkicons.py.",
           "#pragma once", "#include <stdint.h>", "",
           "struct Icon { uint8_t size; const uint8_t *a; };", ""]
    names = list(ICONS)
    for size in (24, 16):
        for n in names:
            px = render(ICONS[n], size)
            data = bytes((px[i] << 4) | px[i + 1] for i in range(0, len(px), 2))
            rows = [", ".join(f"0x{b:02x}" for b in data[i:i + 24]) for i in range(0, len(data), 24)]
            out.append(f"const uint8_t ic_{n}_{size}_a[] = {{\n  " + ",\n  ".join(rows) + "};")
            out.append(f"const Icon IC_{n.upper()}{'' if size == 16 else '_L'} = {{{size}, ic_{n}_{size}_a}};")
    path = os.path.join(os.path.dirname(__file__), "..", "src", "icons.h")
    open(path, "w").write("\n".join(out) + "\n")
    # contact sheet for checking by eye
    sheet = Image.new("L", (len(names) * 30, 54), 0)
    for i, n in enumerate(names):
        for size, y in ((24, 2), (16, 32)):
            px = render(ICONS[n], size)
            im = Image.new("L", (size, size)); im.putdata([v * 17 for v in px])
            sheet.paste(im, (i * 30 + 3, y))
    sheet.resize((sheet.width * 3, sheet.height * 3), Image.Resampling.NEAREST).save(
        os.environ.get("ICON_SHEET", "/tmp/icons.png"))


if __name__ == "__main__":
    main()
