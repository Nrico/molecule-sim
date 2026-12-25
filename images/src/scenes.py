"""One line drawing per scene, drawn on a square: u runs right, v runs towards the viewer, 0 to 1."""
import math
from isoline import OUTLINE, DETAIL, SIGNAL

def on(d, x, y, z, size):
    p = lambda u, v, h=0: (x + u * size, y + v * size, z + h * size)
    def line(pts, **k): d.line([p(*q) for q in pts], **{"width": DETAIL * 1.4, **k})
    def ball(u, v, r, h=0, **k): d.ball(*p(u, v, h + r), r * size, **{"width": DETAIL, **k})
    def disc(u, v, r, h=0, **k): d.disc(*p(u, v, h), r * size, **{"width": DETAIL, **k})
    return p, line, ball, disc
def inkless(big): return SIGNAL if big else SIGNAL * .7

def molecule(d, x, y, z, s):
    p, line, ball, disc = on(d, x, y, z, s)
    c = [(.16, .62, 0), (.28, .45, .03), (.44, .36, .06), (.56, .5, .09), (.46, .67, .07), (.58, .82, .04), (.74, .73, .06), (.76, .53, .07), (.88, .4, .04), (.92, .2, 0)]
    line([(u, v, h + .06) for u, v, h in c], stroke="hi", width=inkless(s > 18))
    for u, v, h in sorted(c, key=lambda q: q[0] + q[1]): ball(u, v, .06, h)
def membrane(d, x, y, z, s):
    p, line, ball, disc = on(d, x, y, z, s)
    for row, sgn in ((.2, 1), (.8, -1)):
        for i in range(7):
            u = .11 + i * .13; hot = i == 3
            for o in (-.025, .025): line([(u + o, row + sgn * .05), (u + o, row + sgn * .25)], stroke="hi" if hot else "ink", width=DETAIL * (2 if hot else 1))
            ball(u, row, .052, fill="hi" if hot else "paper")
def droplets(d, x, y, z, s):
    p, line, ball, disc = on(d, x, y, z, s)
    disc(.36, .4, .24, fill="hi"); disc(.74, .7, .15); disc(.76, .24, .09); disc(.24, .8, .08)
    for u, v in ((.56, .16), (.9, .46), (.5, .86), (.1, .6), (.58, .6), (.9, .9), (.1, .1), (.5, .72)): disc(u, v, .022, fill="ink")
def channel(d, x, y, z, s):
    p, line, ball, disc = on(d, x, y, z, s)
    for u, v in ((.12, .12), (.3, .2), (.14, .36), (.32, .5), (.1, .62), (.28, .76), (.12, .9)): ball(u, v, .045)
    for a, b in ((0, .36), (.64, 1)): q = p(.46, a); d.box(q[0], q[1], q[2], .1 * s, (b - a) * s, .16 * s, width=OUTLINE * .7)
    line([(.36, .5, .04), (.78, .5, .04)], stroke="hi", width=inkless(s > 18)); ball(.8, .5, .055, fill="hi"); ball(.88, .8, .045)
def ratchet(d, x, y, z, s):
    p, line, ball, disc = on(d, x, y, z, s)
    prof = [(.06, 0)]
    for i in range(4): prof += [(.06 + i * .22 + .17, .2), (.06 + (i + 1) * .22, 0)]
    for a, b in zip(prof, prof[1:]): d.poly([p(a[0], .3, a[1]), p(b[0], .3, b[1]), p(b[0], .74, b[1]), p(a[0], .74, a[1])], width=DETAIL)
    line([(u, .74, h) for u, h in prof], width=OUTLINE * .8)
    line([(.14, .52, .37), (.6, .52, .37)], stroke="hi", width=inkless(s > 18)); ball(.64, .52, .07, .3, fill="hi")
def zipper(d, x, y, z, s):
    p, line, ball, disc = on(d, x, y, z, s)
    top = lambda t: .5 - .11 - max(0, t - .55) * .5; bot = lambda t: 1 - top(t); ts = [.06 + i * .088 for i in range(11)]
    for t in ts:
        if t < .58: line([(t, top(t)), (t, bot(t))], width=DETAIL)
        else: line([(t, top(t)), (t, top(t) + .07)], width=DETAIL); line([(t, bot(t)), (t, bot(t) - .07)], width=DETAIL)
    for g in (top, bot): line([(t, g(t)) for t in (.06, .55, .94)], width=OUTLINE)
    disc(.56, .5, .19, fill=None, stroke="hi", width=inkless(s > 18))
def lattice(d, x, y, z, s):
    p, line, ball, disc = on(d, x, y, z, s); g = lambda i: .14 + i * .18
    for i in range(5):
        for v in range(5): disc(g(i), g(v), .012, fill="light", stroke="light")
    c = [(0, 0), (1, 0), (1, 1), (0, 1), (0, 2), (1, 2), (2, 2), (2, 1), (3, 1), (3, 2), (3, 3), (2, 3), (2, 4), (3, 4), (4, 4)]
    line([(g(a), g(b), .04) for a, b in c], width=OUTLINE)
    for a, b in sorted(c, key=sum): ball(g(a), g(b), .05, fill="hi" if (a, b) in ((1, 1), (1, 2), (2, 2), (2, 1), (2, 3)) else "paper")
def microtubules(d, x, y, z, s):
    p, line, ball, disc = on(d, x, y, z, s)
    for i, r in enumerate((.44, .34, .42, .28, .45, .38, .3, .44, .36, .42)):
        a = i * math.pi / 5 + .2; q = (.5 + r * math.cos(a), .5 + r * math.sin(a)); line([(.5, .5, .03), (*q, .03)], width=OUTLINE); ball(*q, .026)
    ball(.5, .5, .1, fill="hi")
def chemotaxis(d, x, y, z, s):
    p, line, ball, disc = on(d, x, y, z, s)
    for r in (.44, .31, .18): disc(.5, .5, r, fill=None, stroke="grey", dash="3 4")
    disc(.5, .5, .08, fill="hi")
    for i in range(14):
        a = i * 2.4; r = .17 + .021 * i; u, v = .5 + r * math.cos(a), .5 + r * math.sin(a); t = a + math.pi + (.5 if i % 3 else -.7) * (i / 14)
        line([(u, v), (u + .085 * math.cos(t), v + .085 * math.sin(t))], width=OUTLINE)
def turing(d, x, y, z, s):
    p, line, ball, disc = on(d, x, y, z, s); w = OUTLINE * 1.3 if s > 18 else OUTLINE
    for k in ([(.1, .1), (.1, .5), (.26, .5), (.26, .9)], [(.26, .1), (.26, .34), (.42, .34), (.42, .74)], [(.42, .1), (.42, .18), (.74, .18), (.74, .34), (.9, .34)], [(.58, .9), (.58, .34)],
              [(.1, .66), (.1, .9)], [(.42, .9), (.42, .88)], [(.74, .9), (.74, .66), (.9, .66), (.9, .5)], [(.9, .1), (.9, .18)], [(.9, .82), (.9, .9)]): line(k, width=w)
    line([(.58, .34), (.58, .5), (.74, .5)], stroke="hi", width=w * 1.25)
def waves(d, x, y, z, s):
    p, line, ball, disc = on(d, x, y, z, s)
    sp = lambda a: (.5 + .026 * a * math.cos(a), .5 + .026 * a * math.sin(a)); n = 110
    line([sp(i / n * 17.2) for i in range(n + 1)], width=OUTLINE); line([sp(i / 40 * 5.4) for i in range(41)], stroke="hi", width=inkless(s > 18))

SCENES = [("Molecule", "A chain folds, melts and refolds", molecule), ("Membrane", "Lipids zip into sheets", membrane), ("Droplets", "Sticky particles condense", droplets),
          ("Channel", "Ions pass a gated pore", channel), ("Ratchet", "Random kicks, one direction", ratchet), ("Zipper", "DNA melts and closes again", zipper),
          ("Lattice", "A protein finds its core", lattice), ("Microtubules", "Filaments grow and collapse", microtubules), ("Chemotaxis", "Bacteria follow a smell", chemotaxis),
          ("Turing", "Spots become mazes", turing), ("Waves", "A cut wave turns into a spiral", waves)]
