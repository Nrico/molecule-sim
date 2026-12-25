"""Isoline: the drawing kit for GitHub graphics. Plain Python, no dependencies. See STYLE.md.

    from isoline import Drawing
    d = Drawing(960, 480, origin=(480, 300), scale=6)
    d.box(0, 0, 0, 20, 12, 4)                 # x, y, z, then width, depth, height
    d.label((20, 0, 4), "Sensor", dx=60)
    d.save("images/part")                      # writes part-light.svg and part-dark.svg
"""
import math, pathlib, re

THEMES = {
    "light": dict(paper="#FFFFFF", ink="#000000", grey="#6E6E6E", light="#D9D9D9", hi="#00C4B4", on="#000000"),
    "dark":  dict(paper="#0D1117", ink="#FFFFFF", grey="#9A9A9A", light="#3A3F45", hi="#2FE0D0", on="#000000"),
    "css":   dict(paper="var(--paper)", ink="var(--ink)", grey="var(--grey)", light="var(--light)", hi="var(--hi)", on="var(--on)"),
}
OUTLINE, DETAIL, SIGNAL = 2.5, 1.25, 4.0        # the only three line weights
C30, S30 = math.cos(math.pi / 6), .5

# ---- lettering: one stroke per line, capitals 6 units high ---------------------------------
_O = "M1.5 0H2.5Q4 0 4 1.5V4.5Q4 6 2.5 6H1.5Q0 6 0 4.5V1.5Q0 0 1.5 0Z"
_o = "M1.2 2H2Q3.2 2 3.2 3.2V4.8Q3.2 6 2 6H1.2Q0 6 0 4.8V3.2Q0 2 1.2 2Z"
GLYPHS = {
    "A": (4, "M0 6V1.5Q0 0 1.5 0H2.5Q4 0 4 1.5V6M0 3.6H4"), "B": (4, "M0 0H2.6Q3.8 0 3.8 1.4T2.6 2.8H0M2.6 2.8Q4 2.8 4 4.4T2.6 6H0V0"),
    "C": (3.8, "M3.8 0H1.5Q0 0 0 1.5V4.5Q0 6 1.5 6H3.8"), "D": (4, "M0 0H2.5Q4 0 4 1.5V4.5Q4 6 2.5 6H0Z"), "E": (3.6, "M3.6 0H0V6H3.6M0 3H3.1"),
    "F": (3.6, "M3.6 0H0V6M0 3H3.1"), "G": (4, "M4 0H1.5Q0 0 0 1.5V4.5Q0 6 1.5 6H4V3.2H2.4"), "H": (4, "M0 0V6M4 0V6M0 3H4"), "I": (0, "M0 0V6"),
    "J": (3, "M3 0V4.5Q3 6 1.5 6H0"), "K": (3.8, "M0 0V6M3.8 0L0 3.5M1.3 2.3L3.8 6"), "L": (3.3, "M0 0V6H3.3"), "M": (5, "M0 6V0L2.5 3.6L5 0V6"),
    "N": (4, "M0 6V0L4 6V0"), "O": (4, _O), "P": (4, "M0 6V0H2.5Q4 0 4 1.6T2.5 3.2H0"), "Q": (4, _O + "M2.6 4.4L4.2 6.5"),
    "R": (4, "M0 6V0H2.5Q4 0 4 1.6T2.5 3.2H0M2.1 3.2L4 6"), "S": (4, "M3.8 0H1.4Q0 0 0 1.5T1.4 3H2.6Q4 3 4 4.5T2.6 6H.2"), "T": (4, "M0 0H4M2 0V6"),
    "U": (4, "M0 0V4.5Q0 6 1.5 6H2.5Q4 6 4 4.5V0"), "V": (4, "M0 0L2 6L4 0"), "W": (6, "M0 0L1.5 6L3 1.4L4.5 6L6 0"), "X": (4, "M0 0L4 6M4 0L0 6"),
    "Y": (4, "M0 0L2 3L4 0M2 3V6"), "Z": (4, "M0 0H4L0 6H4"),
    "a": (3.2, "M.4 2H2Q3.2 2 3.2 3.2V6H1.3Q0 6 0 4.85T1.3 3.7H3.2"), "b": (3.2, "M0 0V6H2Q3.2 6 3.2 4.8V3.2Q3.2 2 2 2H0"), "c": (2.9, "M2.9 2H1.2Q0 2 0 3.2V4.8Q0 6 1.2 6H2.9"),
    "d": (3.2, "M3.2 0V6H1.2Q0 6 0 4.8V3.2Q0 2 1.2 2H3.2"), "e": (3.2, "M3 6H1.2Q0 6 0 4.8V3.2Q0 2 1.2 2H2Q3.2 2 3.2 3.2V4H0"), "f": (2.1, "M2.2 0H1.9Q.7 0 .7 1.2V6M0 2H2.1"),
    "g": (3.2, "M3.2 6H1.2Q0 6 0 4.8V3.2Q0 2 1.2 2H3.2V6.6Q3.2 7.8 2 7.8H.4"), "h": (3.2, "M0 0V6M0 2H2Q3.2 2 3.2 3.2V6"), "i": (0, "M0 2V6M0 .2V.22"), "j": (.9, "M.9 2V6.6Q.9 7.8 0 7.8M.9 .2V.22"),
    "k": (3, "M0 0V6M3 2L0 4.5M1.1 3.6L3 6"), "l": (.8, "M0 0V5Q0 6 .8 6"), "m": (5, "M0 6V2H1.4Q2.5 2 2.5 3.2V6M2.5 3.2Q2.5 2 3.8 2Q5 2 5 3.2V6"), "n": (3.2, "M0 6V2H2Q3.2 2 3.2 3.2V6"),
    "o": (3.2, _o), "p": (3.2, "M0 8V2H2Q3.2 2 3.2 3.2V4.8Q3.2 6 2 6H0"), "q": (3.2, "M3.2 8V2H1.2Q0 2 0 3.2V4.8Q0 6 1.2 6H3.2"), "r": (1.9, "M0 6V2M0 3.4Q.2 2 1.9 2"),
    "s": (3.1, "M2.9 2H1Q0 2 0 3T1 4H2.1Q3.1 4 3.1 5T2.1 6H.1"), "t": (2.1, "M.7 .5V4.8Q.7 6 1.8 6H2.1M0 2H2.1"), "u": (3.2, "M0 2V4.8Q0 6 1.2 6H3.2V2"), "v": (3.2, "M0 2L1.6 6L3.2 2"),
    "w": (4.8, "M0 2L1.2 6L2.4 2.8L3.6 6L4.8 2"), "x": (3, "M0 2L3 6M3 2L0 6"), "y": (3.2, "M0 2V4.8Q0 6 1.2 6H3.2M3.2 2V6.6Q3.2 7.8 2 7.8H.4"), "z": (3, "M0 2H3L0 6H3"),
    "0": (4, _O), "1": (1.4, "M0 1.2L1.4 0V6"), "2": (3.8, "M.1 0H2.4Q3.8 0 3.8 1.5T2.4 3H1.4Q0 3 0 4.5V6H3.8"), "3": (3.8, "M0 0H2.4Q3.8 0 3.8 1.5T2.4 3H1M2.4 3Q3.8 3 3.8 4.5T2.4 6H0"),
    "4": (3.8, "M.4 0V2.9Q.4 3.9 1.4 3.9H3.8M3 1.8V6"), "5": (3.8, "M3.6 0H0V2.6H2.3Q3.8 2.6 3.8 4.3T2.3 6H0"), "6": (3.8, "M3.4 0H1.4Q0 0 0 1.5V4.5Q0 6 1.4 6H2.4Q3.8 6 3.8 4.4T2.4 2.8H0"),
    "7": (3.8, "M0 0H3.8L1.4 6"), "8": (3.8, "M1.5 3Q.2 3 .2 1.5T1.5 0H2.3Q3.6 0 3.6 1.5T2.3 3H1.5Q0 3 0 4.5T1.5 6H2.3Q3.8 6 3.8 4.5T2.3 3"), "9": (3.8, "M.4 6H2.4Q3.8 6 3.8 4.5V1.5Q3.8 0 2.4 0H1.4Q0 0 0 1.6T1.4 3.2H3.8"),
    " ": (1.8, ""), ".": (0, "M0 5.98V6"), ",": (.4, "M.4 5.7L0 7"), "-": (2, "M0 3.6H2"), "+": (3, "M0 3.6H3M1.5 2.1V5.1"), ":": (0, "M0 2.6V2.62M0 5.98V6"), "/": (2.4, "M0 7L2.4 -.6"),
    "'": (0, "M0 0V1.3"), "(": (1, "M1 -.6Q0 .4 0 1.8V4.6Q0 6 1 7"), ")": (1, "M0 -.6Q1 .4 1 1.8V4.6Q1 6 0 7"), "%": (4.4, "M.4 6L4 0M0 .9Q0 0 .8 0T1.6 .9T.8 1.8T0 .9M2.8 5.1Q2.8 4.2 3.6 4.2T4.4 5.1T3.6 6T2.8 5.1"), "×": (2.6, "M0 2.6L2.6 5.2M2.6 2.6L0 5.2"),
    "?": (3.2, "M0 0H2Q3.2 0 3.2 1.3T1.6 3.2V4.2M1.6 5.98V6"), "!": (0, "M0 0V4.2M0 5.98V6"), "&": (4.4, "M4.2 6L1 1.9Q.2 0 1.6 0T2.4 1.9L.7 3.1Q-.4 4 .2 5.2T2 6Q3.8 5.8 4.2 3.4"), "_": (3, "M0 6.6H3"),
}
GAP = 1.45   # space between letters

def text_width(s, size):
    """Width in pixels of s set with capitals `size` pixels high."""
    return (sum(GLYPHS[c][0] + GAP for c in s) - GAP) * size / 6

def letters(s, x, y, size):
    """Path data for s, with its baseline at y."""
    k, out = size / 6, []
    for c in s:
        w, d = GLYPHS[c]; i = 0; op = ""
        for t in re.findall(r"[A-Za-z]|-?(?:\d+\.?\d*|\.\d+)", d):
            if t.isalpha(): op = t; i = 0; out.append(t); continue
            horiz = op == "H" or (op != "V" and i % 2 == 0); v = float(t)
            out.append(f"{x + v * k:.1f} " if horiz else f"{y + (v - 6) * k:.1f} "); i += 1
        x += (w + GAP) * k
    return "".join(out).replace(" M", "M").strip()

class Drawing:
    """x runs down-right, y runs down-left, z runs up. Draw from the back to the front."""
    def __init__(self, width, height, origin=None, scale=1., title=""):
        self.w, self.h, self.s, self.title = width, height, scale, title
        self.ox, self.oy = origin or (width / 2, height / 2)
        self.parts = []

    def at(self, p):
        x, y, z = p if len(p) == 3 else (*p, 0)
        return self.ox + (x - y) * C30 * self.s, self.oy + ((x + y) * S30 - z) * self.s

    # -- flat things ------------------------------------------------------------------------
    def raw(self, s): self.parts.append(s)
    def path(self, d, stroke="ink", width=DETAIL, fill=None, cls="", dash=""):
        self.raw(f'<path d="{d}" fill="{f"{{{fill}}}" if fill else "none"}"' + (f' stroke="{{{stroke}}}" stroke-width="{width}"' if stroke else "")
                 + (f' stroke-dasharray="{dash}"' if dash else "") + (f' class="{cls}"' if cls else "") + "/>")
    def round(self, cx, cy, a, b, **k):
        """Ellipse, a half-width and b half-height, in pixels."""
        self.path(f"M{cx - a:.2f} {cy:.2f}A{a:.2f} {b:.2f} 0 0 1 {cx + a:.2f} {cy:.2f}A{a:.2f} {b:.2f} 0 0 1 {cx - a:.2f} {cy:.2f}Z", **k)
    def text(self, x, y, s, size=13, color="ink", width=None, anchor="start", cls=""):
        x -= {"start": 0, "middle": .5, "end": 1}[anchor] * text_width(s, size)
        self.path(letters(s, x, y, size), color, width or round(max(1.25, size * .115), 2), cls=cls)

    # -- isometric things -------------------------------------------------------------------
    def d(self, pts, close=True): return "M" + "L".join("%.1f %.1f" % self.at(p) for p in pts) + ("Z" if close else "")
    def poly(self, pts, **k): k.setdefault("fill", "paper"); self.path(self.d(pts), **k)
    def line(self, pts, **k): self.path(self.d(pts, False), **k)
    def plate(self, x, y, z, w, d, r=0, **k):
        """Horizontal rectangle, with corner radius r."""
        k.setdefault("fill", "paper"); self.path(self.d(round_rect(x, y, w, d, r, z)), **k)
    def box(self, x, y, z, w, d, h, r=0, width=OUTLINE, inner=DETAIL, fill="paper", top=None, stroke="ink"):
        """Solid with a heavy silhouette and light inner edges."""
        t = round_rect(x, y, w, d, r, z + h); b = round_rect(x, y, w, d, r, z)
        self.raw_hull(t + b, fill, stroke, width)
        self.path(self.d(t), fill=top or fill, stroke=stroke, width=inner)
        if not r: self.line([(x + w, y + d, z), (x + w, y + d, z + h)], width=inner, stroke=stroke)
        self.raw_hull(t + b, None, stroke, width)
    def raw_hull(self, pts, fill, stroke, width):
        self.path("M" + "L".join("%.1f %.1f" % p for p in convex([self.at(p) for p in pts])) + "Z", fill=fill, stroke=stroke, width=width)
    def disc(self, x, y, z, r, **k):
        """Horizontal circle."""
        k.setdefault("fill", "paper"); cx, cy = self.at((x, y, z)); a = r * self.s * math.sqrt(1.5); b = a / math.sqrt(3)
        self.round(cx, cy, a, b, **k)
    def ball(self, x, y, z, r, **k):
        """Sphere: a circle in any view."""
        k.setdefault("fill", "paper"); cx, cy = self.at((x, y, z)); a = r * self.s
        self.round(cx, cy, a, a, **k)
    def cylinder(self, x, y, z, r, h, width=OUTLINE, fill="paper", top=None):
        (cx, cy), (_, ty) = self.at((x, y, z)), self.at((x, y, z + h)); a = r * self.s * math.sqrt(1.5); b = a / math.sqrt(3)
        self.path(f"M{cx - a:.1f} {ty:.1f}V{cy:.1f}a{a:.1f} {b:.1f} 0 0 0 {2 * a:.1f} 0V{ty:.1f}a{a:.1f} {b:.1f} 0 0 0 {-2 * a:.1f} 0Z", fill=fill, width=width)
        self.disc(x, y, z + h, r, fill=top or fill, width=DETAIL)
    def grid(self, x, y, w, d, step, z=0):
        """Light grey floor grid."""
        out, i = "", 0
        while i <= w + 1e-6: out += self.d([(x + i, y, z), (x + i, y + d, z)], False); i += step
        i = 0
        while i <= d + 1e-6: out += self.d([(x, y + i, z), (x + w, y + i, z)], False); i += step
        self.path(out, stroke="light", width=DETAIL)
    def label(self, p, text, dx=60, dy=0, sub=None, size=13, hi=False, drop=False):
        """Leader from an open dot to a label. dx < 0 puts the label on the left."""
        x, y = self.at(p); ex, ey = x + dx, y + dy; side = 1 if dx > 0 else -1
        if drop: d = f"M{x:.1f} {y:.1f}V{ey:.1f}H{ex:.1f}"            # straight down first, then level
        elif dy:                                 # slope at 30 degrees first, then run level
            run = min(abs(dy) / math.tan(math.pi / 6), abs(dx)); d = f"M{x:.1f} {y:.1f}L{x + side * run:.1f} {ey:.1f}H{ex:.1f}"
        else: d = f"M{x:.1f} {y:.1f}H{ex:.1f}"
        self.path(d, stroke="grey"); self.path(f"M{x - 3.5:.1f} {y:.1f}a3.5 3.5 0 1 0 7 0a3.5 3.5 0 1 0 -7 0Z", fill="hi" if hi else "paper", width=DETAIL)
        a = "start" if side > 0 else "end"; self.text(ex + side * 9, ey + size / 2 - (size * .8 if sub else 0), text, size, anchor=a)
        if sub: self.text(ex + side * 9, ey + size / 2 + size * .75, sub, size * .82, "grey", anchor=a)

    # -- output -----------------------------------------------------------------------------
    def svg(self, theme="light", background=True, extra=""):
        t = THEMES[theme]; body = "".join(self.parts)
        for k, v in t.items(): body = body.replace("{" + k + "}", v)
        bg = f'<rect width="{self.w}" height="{self.h}" fill="{t["paper"]}"/>' if background else ""
        return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {self.w} {self.h}" width="{self.w}" height="{self.h}" stroke-linecap="round" stroke-linejoin="round"{extra}>'
                + (f"<title>{self.title}</title>" if self.title else "") + bg + body + "</svg>")
    def save(self, path):
        for t in ("light", "dark"): pathlib.Path(f"{path}-{t}.svg").write_text(self.svg(t) + "\n")

def round_rect(x, y, w, d, r, z, n=5):
    if not r: return [(x, y, z), (x + w, y, z), (x + w, y + d, z), (x, y + d, z)]
    out = []
    for cx, cy, a in [(x + w - r, y + r, -90), (x + w - r, y + d - r, 0), (x + r, y + d - r, 90), (x + r, y + r, 180)]:
        out += [(cx + r * math.cos(math.radians(a + 90 * i / n)), cy + r * math.sin(math.radians(a + 90 * i / n)), z) for i in range(n + 1)]
    return out

def convex(pts):
    pts = sorted(set((round(a, 2), round(b, 2)) for a, b in pts))
    def half(ps):
        h = []
        for p in ps:
            while len(h) > 1 and (h[-1][0] - h[-2][0]) * (p[1] - h[-2][1]) - (h[-1][1] - h[-2][1]) * (p[0] - h[-2][0]) <= 0: h.pop()
            h.append(p)
        return h[:-1]
    return half(pts) + half(pts[::-1])

def picture(path, alt, width=None):
    """The README markup that shows the dark drawing to people using GitHub's dark theme."""
    w = f' width="{width}"' if width else ""
    return (f'<picture>\n  <source media="(prefers-color-scheme: dark)" srcset="{path}-dark.svg">\n  <img src="{path}-light.svg"{w} alt="{alt}">\n</picture>')
