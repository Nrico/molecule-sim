#!/usr/bin/env python3
"""Redraw every picture in this repository, in light and dark versions. Plain Python."""
import pathlib, sys
HERE = pathlib.Path(__file__).resolve().parent; sys.path.insert(0, str(HERE / "src"))
from isoline import Drawing, OUTLINE, DETAIL, SIGNAL
from parts import s3_mini_pro, laptop, cable, slab
from scenes import SCENES, molecule, waves, turing

def hero():
    d = Drawing(1200, 620, (800, 318), 7.4, "Molecule Sim: a one-inch board with a molecule above its screen")
    d.grid(-10, -10, 45, 55, 5); sx, sy, sz, n = s3_mini_pro(d, 0, 0)
    X, Y, Z, N = sx - 6, sy - 6, sz + 25, n + 12
    for a, b in ((0, 0), (0, 1), (1, 0), (1, 1)): d.line([(sx + a * n, sy + b * n, sz), (X + a * N, Y + b * N, Z)], stroke="grey", dash="2 6")
    d.plate(X, Y, Z, N, N, width=OUTLINE); molecule(d, X, Y, Z, N)
    d.text(56, 262, "Molecule Sim", 48); d.text(58, 312, "Eleven small worlds of molecules, cells", 14.5, "grey"); d.text(58, 342, "and waves on a one-inch board", 14.5, "grey")
    d.save(HERE / "hero")

def board():
    d = Drawing(1200, 540, (590, 90), 11.5, "The LOLIN S3 Mini Pro and its controls"); s3_mini_pro(d, 0, 0, screen=waves)
    d.label((19.1, 1.7, 5.1), "RGB light", 210, 0, "Follows the scene"); d.label((20.3, 12, 6.1), "Screen", 170, 0, "0.85 inch, 128 × 128 pixels")
    d.label((20, 30.2, 5.9), "Right button", 290, 55, "Pause"); d.label((12.7, 30.2, 5.9), "Middle button", 362, 150, "Start the scene again", drop=True)
    d.label((5.4, 30.2, 5.9), "Left button", -150, -40, "Tap: autopilot on or off", hi=True); d.text(*[d.at((5.4, 30.2, 5.9))[0] - 159, d.at((5.4, 30.2, 5.9))[1] - 6], "Hold: next scene", 10.7, "grey", anchor="end")
    d.label((1, 30.5, 2.8), "Reset", -110, 50); d.label((12, 35.2, 1.6), "USB-C", -170, 60, "Power and installing")
    d.label((1.35, 7.7, 4.4), "Tilt and shake", -200, 0, "Tilt pushes, a shake adds heat")
    d.save(HERE / "board")

def steps():
    d = Drawing(1200, 430, scale=3.3, title="Plug in, press Install, choose the board, watch"); y = 205
    names = [("1  Plug in", "USB-C cable that carries data"), ("2  Press Install", "In Chrome or Edge"), ("3  Choose the board", "USB JTAG/serial debug unit"), ("4  Watch", "The tour starts by itself")]
    d.path(f"M60 330H1140", stroke="light", width=DETAIL)
    for i, (a, b) in enumerate(names):
        x = 60 + i * 285; d.path(f"M{x} 324V336", stroke="ink", width=OUTLINE); d.text(x, 366, a, 15); d.text(x, 392, b, 10.5, "grey")
    d.ox, d.oy, d.s = 112, 190, 2.5; laptop(d, -8, 0, w=30, dep=20); cable(d, [(22, 12, .8), (38.7, 12, .8), (38.7, -4.5, .8)]); s3_mini_pro(d, 26, -40)
    def window(x0, rows):
        d.ox, d.oy, d.s = x0, 135, 3.6; d.box(0, 0, 0, 42, 30, 1.4, r=1.5); d.line([(0, 5, 1.4), (42, 5, 1.4)]); [d.disc(3 + k * 2.6, 2.5, 1.4, .7) for k in range(3)]; rows()
    def install():
        d.box(4, 9, 1.4, 14, 14, .6, width=DETAIL); d.line([(22, 10, 1.4), (38, 10, 1.4)], stroke="grey"); d.line([(22, 14, 1.4), (34, 14, 1.4)], stroke="grey"); d.box(22, 18.5, 1.4, 16, 6, 1.8, r=1.2, fill="hi", top="hi", width=OUTLINE * .8)
    def choose():
        d.plate(3, 8, 1.4, 36, 5.5, r=1, fill="hi", width=DETAIL); d.line([(6, 10.7, 1.4), (27, 10.7, 1.4)], width=OUTLINE, stroke="on")
        for v in (17, 21): d.line([(6, v, 1.4), (24 + (v - 17), v, 1.4)], stroke="grey")
        d.plate(26, 23, 1.4, 13, 4.5, r=1, width=DETAIL)
    window(438, install); window(723, choose)
    d.ox, d.oy, d.s = 1032, 128, 4.4; s3_mini_pro(d, 0, 0, screen=turing); d.save(HERE / "steps")

def inside():
    d = Drawing(1200, 500, (245, 110), 7.4, "How the program is split between the chip's two cores"); [d.grid(x, y, 40, 40, 5) for x, y in ((-8, -18), (38, -66))]
    def core(x, y, name, rows):
        d.box(x, y, 0, 24, 24, 5, r=2)
        d.plate(x + 3, y + 3, 5, 18, 18, r=1, width=DETAIL)
        for i in range(5): [d.line([(x + 5 + i * 3.5, y + 24, 1.2), (x + 5 + i * 3.5, y + 26, 1.2), (x + 5 + i * 3.5, y + 26, 0)], width=DETAIL), d.line([(x + 24, y + 5 + i * 3.5, 1.2), (x + 26, y + 5 + i * 3.5, 1.2), (x + 26, y + 5 + i * 3.5, 0)], width=DETAIL)]
        for i, r in enumerate(rows): d.line([(x + 6, y + 6.5 + i * 3.6, 5), (x + 6 + r, y + 6.5 + i * 3.6, 5)], stroke="ink", width=DETAIL * 1.4)
    core(0, -10, "", (12, 8, 11, 6))
    cable(d, [(24, 2, 1), (44, 2, 1), (44, -14, 1)]); core(46, -58, "", (9, 12, 7, 10))
    d.box(37, -26, 0, 14, 12, 3, r=1.5); d.line([(40, -20, 3), (48, -20, 3)], width=DETAIL * 1.4)
    cable(d, [(51, -20, 1), (58, -20, 1), (58, -34, 1)])
    for x, a, b in ((130, "Core 0", "Runs the physics, one step every 30 ms"), (520, "Snapshot", "A finished frame, handed over whole"), (860, "Core 1", "Draws it, reads the buttons and tilt")):
        d.text(x, 430, a, 17); d.text(x, 460, b, 10.8, "grey")
    d.save(HERE / "inside")

def tiles():
    d = Drawing(1200, 900, scale=5.2, title="The eleven scenes")
    for i, (name, line, draw) in enumerate(SCENES):
        d.ox, d.oy = 165 + (i % 4) * 290, 50 + (i // 4) * 300; d.box(0, 0, 0, 24, 24, 1.6); draw(d, 1.5, 1.5, 1.6, 21)
        x = d.ox - 112; d.text(x, d.oy + 182, name, 14); d.text(x, d.oy + 206, line, 9.6, "grey")
    d.save(HERE / "scenes")

if __name__ == "__main__":
    for f in (hero, board, steps, inside, tiles): f()
