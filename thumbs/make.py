"""Draws thumbs/amps.png, the install page's tile picture for amps.

Line art on a transparent background, 300 x 240 (5:4), for the light page
(the page inverts lightness in dark mode). Drawn from scratch in the style of
the unit's effect pages: a little combo amp for amp, its four knobs in the
colours of the unit's four knobs and a grille of red squares, and a cassette
for porta, with its two reels and the 4 of a four-track. Colours are the
Field's screen palette.

    python3 make.py            (needs Pillow)
"""

import math
import os
from PIL import Image, ImageDraw

K = 4                      # drawn at 4x, then reduced: smooth lines
W, H = 300, 240
RED = (0xE5, 0x28, 0x17, 255)
OCHRE = (0x8A, 0x65, 0x3C, 255)
BLUE = (0x3C, 0x60, 0x87, 255)
INK = (0x00, 0x00, 0x05, 255)
GREY = (0xA2, 0xA4, 0xA6, 255)
LINE = 3                   # stroke width at the final size


def s(v):
    return int(round(v * K))


def line(d, pts, col, w=LINE):
    d.line([(s(x), s(y)) for x, y in pts], fill=col, width=s(w), joint="curve")
    for x, y in (pts[0], pts[-1]):                     # round ends
        r = w / 2
        d.ellipse([s(x - r), s(y - r), s(x + r), s(y + r)], fill=col)


def arc_pts(cx, cy, r, a0, a1, n=12):
    """Points along a circle's arc, degrees, y down (as PIL's angles)."""
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)),
             cy + r * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]


def rounded(d, x0, y0, x1, y1, r, col, w=LINE):
    pts = (arc_pts(x0 + r, y0 + r, r, 180, 270) + arc_pts(x1 - r, y0 + r, r, 270, 360)
           + arc_pts(x1 - r, y1 - r, r, 0, 90) + arc_pts(x0 + r, y1 - r, r, 90, 180))
    line(d, pts + [pts[0]], col, w)


def circle(d, cx, cy, r, col, w=LINE):
    pts = arc_pts(cx, cy, r, 0, 360, 36)
    line(d, pts, col, w)


def knob(d, cx, cy, r, col, angle):
    circle(d, cx, cy, r, col, 2.5)
    a = math.radians(angle)
    line(d, [(cx, cy), (cx + (r - 1) * math.cos(a), cy + (r - 1) * math.sin(a))], col, 2.5)


def combo(d, x, y):
    """A combo amp: cabinet, handle, the control strip with four knobs and three lights, a grille of squares."""
    w, h = 130, 152
    line(d, arc_pts(x + w / 2, y + 12, 34, 200, 340), INK)                 # the handle
    rounded(d, x, y, x + w, y + h, 10, INK)                                 # the cabinet
    line(d, [(x, y + 40), (x + w, y + 40)], INK)                            # the strip's lower edge
    for i, (col, ang) in enumerate([(BLUE, 300), (OCHRE, 250), (GREY, 200), (RED, 20)]):
        knob(d, x + 22 + i * 25, y + 22, 8.5, col, ang)
    for j in range(3):                                                      # the lights
        r = 2.4
        cx, cy = x + w - 16, y + 12 + j * 8
        d.ellipse([s(cx - r), s(cy - r), s(cx + r), s(cy + r)], fill=GREY if j else RED)
    gx0, gy0, n_x, n_y, p, q = x + 14, y + 52, 8, 6, 13.2, 9          # the grille: red squares
    for i in range(n_x):
        for j in range(n_y):
            cx, cy = gx0 + i * p, gy0 + j * 14.6
            d.rectangle([s(cx), s(cy), s(cx + q), s(cy + q)], fill=RED)
    for fx in (x + 22, x + w - 34):                                         # the feet
        line(d, [(fx, y + h + 5), (fx + 12, y + h + 5)], INK, 4)


def cassette(d, x, y):
    """A cassette: the shell, its label window with two reels, the 4, the head opening below."""
    w, h = 124, 80
    rounded(d, x, y, x + w, y + h, 7, OCHRE)
    rounded(d, x + 12, y + 14, x + w - 12, y + 50, 5, INK, 2.5)            # the window
    for cx in (x + 40, x + w - 40):                                         # the reels and their spokes
        circle(d, cx, y + 32, 13, GREY, 3)
        circle(d, cx, y + 32, 4.5, INK, 2.5)
        for a in (90, 210, 330):
            r0, r1 = 5, 12
            t = math.radians(a)
            line(d, [(cx + r0 * math.cos(t), y + 32 + r0 * math.sin(t)), (cx + r1 * math.cos(t), y + 32 + r1 * math.sin(t))], INK, 2)
    line(d, [(x + 26, y + h), (x + 34, y + 60), (x + w - 34, y + 60), (x + w - 26, y + h)], OCHRE, 2.5)
    for cx in (x + 48, x + w - 48):
        rounded(d, cx - 3.5, y + 66, cx + 3.5, y + 73, 1.5, OCHRE, 2)
    rounded(d, x + w - 22, y + 4, x + w - 10, y + 13, 1, OCHRE, 1.8)     # the four-track's box, with a 4 in it
    line(d, [(x + w - 14, y + 11.5), (x + w - 14, y + 5.5), (x + w - 18.5, y + 10), (x + w - 12, y + 10)], OCHRE, 1.5)


def main():
    im = Image.new("RGBA", (W * K, H * K), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    combo(d, 14, 52)
    cassette(d, 162, 124)
    out = im.resize((W, H), Image.LANCZOS)
    out.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "amps.png"), optimize=True)


if __name__ == "__main__":
    main()
