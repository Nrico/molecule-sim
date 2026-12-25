"""Ready-made parts for Isoline drawings: boards, laptops, windows, cables. Sizes in millimetres."""
import math
from isoline import OUTLINE, DETAIL, SIGNAL, letters, text_width

def slab(d, outline, z, h, width=OUTLINE, fill="paper"):
    """Extrude any flat outline."""
    n = len(outline)
    edges = sorted(range(n), key=lambda i: sum(outline[i]) + sum(outline[(i + 1) % n]))
    for i in edges:
        a, b = outline[i], outline[(i + 1) % n]
        d.poly([(*a, z), (*b, z), (*b, z + h), (*a, z + h)], width=width, fill=fill)
    d.poly([(*p, z + h) for p in outline], width=width, fill=fill)

def s3_mini_pro(d, x, y, z=0, screen=None, lit=None):
    """LOLIN S3 Mini Pro, 25.4 x 34.3 mm, buttons and USB towards the viewer.
    screen(d, x, y, z, size) draws on the display. lit names one part to pick out in turquoise."""
    f = lambda part: "hi" if lit == part else "paper"
    d.box(x + 8.2, y + 27, z, 9, 8.2, 3.2, r=0, fill=f("usb"), top=f("usb"))
    d.box(x - .1, y + 29, z + 2, 2.4, 3, 1.2, fill=f("reset"), width=DETAIL)
    a = [(4 - 4 * math.cos(t), 4 - 4 * math.sin(t)) for t in [i * math.pi / 12 for i in range(7)]]
    o = a + [(25.4 - p, q) for p, q in a[::-1]] + [(25.4, 33.3), (24.4, 34.3), (2.9, 34.3), (1.9, 33.3), (1.9, 27.6), (0, 26.7)]
    slab(d, [(x + p, y + q) for p, q in o], z + 3.2, 1.2); t = z + 4.4
    for px in (2.5, 22.9): d.disc(x + px, y + 3.3, t, 1)
    for i in range(8):
        for px in (1.35, 24.05): d.disc(x + px, y + 7.7 + 2.54 * i, t, .72)
    d.box(x + 18.2, y + .9, t, 1.8, 1.6, .7, width=DETAIL, fill=f("led"), top=f("led"))
    d.box(x + 4, y + 5.4, t, 17.4, 20.4, 1.7)
    s = (x + 5.1, y + 9.4, t + 1.7, 15.2)
    d.plate(s[0], s[1], s[2], 15.2, 15.2, width=DETAIL, fill=f("screen"))
    if screen: screen(d, *s)
    for px, name in ((5.4, "left"), (12.7, "middle"), (20, "right")):
        d.box(x + px - 1.5, y + 28.2, t, 3, 4, .9, width=DETAIL); d.cylinder(x + px, y + 30.2, t + .9, .85, .6, width=DETAIL, top=f(name))
    return s

def laptop(d, x, y, z=0, w=46, dep=30, content=None):
    """Open laptop facing the viewer. content(p) draws on the display; p(u, v) maps 0..1 to a point."""
    h = 28; d.poly([(x, y, z + 1.6), (x + w, y, z + 1.6), (x + w, y, z + h), (x, y, z + h)], width=OUTLINE)
    p = lambda u, v: (x + 2 + u * (w - 4), y, z + h - 2 - v * (h - 5.6))
    d.poly([p(0, 0), p(1, 0), p(1, 1), p(0, 1)], width=DETAIL)
    if content: content(p)
    d.box(x, y, z, w, dep, 1.6, r=0)
    for r in range(4): d.line([(x + 4, y + 5 + r * 3, z + 1.6), (x + w - 4, y + 5 + r * 3, z + 1.6)], stroke="grey", width=DETAIL, dash="7 4")
    d.plate(x + w / 2 - 6, y + 19, z + 1.6, 12, 8, r=1, width=DETAIL)

def cable(d, pts, r=3, color="hi", width=SIGNAL, cls=""):
    """A line through the points with rounded corners. Runs only along the axes."""
    out = "M%.1f %.1f" % d.at(pts[0])
    for a, b, c in zip(pts, pts[1:], pts[2:]):
        cut = lambda p, q: tuple(p[i] + (q[i] - p[i]) * min(.5, r / max(1e-6, math.dist(p, q))) for i in range(3))
        out += "L%.1f %.1fQ%.1f %.1f %.1f %.1f" % (*d.at(cut(b, a)), *d.at(b), *d.at(cut(b, c)))
    d.path(out + "L%.1f %.1f" % d.at(pts[-1]), stroke=color, width=width, cls=cls)
