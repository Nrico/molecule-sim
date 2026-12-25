#!/usr/bin/env python3
"""Pack the firmware, the drawings, the previews and the flashing code into ../docs/index.html.

  python3 build.py            use the firmware already built
  python3 build.py --compile  run PlatformIO first
"""
import base64, gzip, hashlib, json, pathlib, re, subprocess, sys
HERE = pathlib.Path(__file__).resolve().parent; ROOT = HERE.parent
sys.path.insert(0, str(ROOT / "images/src"))
from isoline import Drawing, GLYPHS, GAP, OUTLINE, DETAIL, SIGNAL
from parts import s3_mini_pro, laptop, cable
from scenes import SCENES
BOOT_APP0 = pathlib.Path.home() / ".platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
# Builds that were released before this one: [size, md5]. The page offers to update boards that have them.
OLDER = [[463632, "fd1f20a737af92a4d6fcccf8aa945fef"]]
b64 = lambda b: base64.b64encode(b).decode()
pack = lambda b: b64(gzip.compress(b, 9, mtime=0))

if "--compile" in sys.argv: subprocess.run(["pio", "run", "-e", "molecule"], cwd=ROOT, check=True)
b = ROOT / ".pio/build/molecule"; app = (b / "firmware.bin").read_bytes(); built = (b / "firmware.bin").stat().st_mtime
newer = [f.name for f in [*(ROOT / "src").rglob("*"), ROOT / "platformio.ini"] if f.is_file() and f.stat().st_mtime > built]
if newer and "--compile" not in sys.argv: sys.exit(f"{', '.join(newer)} changed after the firmware was built. Run with --compile.")
assert app[0] == 0xE9 and app[12] == 9, "not an ESP32-S3 app"
boot = [(0x0, (b / "bootloader.bin").read_bytes()), (0x8000, (b / "partitions.bin").read_bytes()), (0xE000, BOOT_APP0.read_bytes())]
# Other projects keep settings at 0x9000-0xDFFF. Nothing may be written there.
assert all(a + len(d) <= 0x9000 or a >= 0xE000 for a, d in boot) and 0xE000 + len(boot[2][1]) <= 0x10000
app += b"\xff" * (-len(app) % 4)

# ---- the picture: a laptop, a board, and the cable that shows progress ----
d = Drawing(760, 440, scale=8.6)
d.ox, d.oy = 556, 74; d.grid(-8, -8, 42, 52, 6); usb = d.at((12.7, 35.4, 1.6))
d.ox, d.oy, d.s = 150, 212, 4
side = d.at((38, 16, .8)); dx, dy = usb[0] - side[0], usb[1] - side[1]; c, s = 3 ** .5 / 2, .5
a, e = (dx / c + dy / s) / 2, (dx / c - dy / s) / 2                       # down-right, then up-right
p0 = (38, 16, .8); p1 = (38 + a / d.s, 16, .8); p2 = (38 + a / d.s, 16 - e / d.s, .8)
def on_laptop(p):
    d.poly([p(.12, .2), p(.42, .2), p(.42, .66), p(.12, .66)], width=DETAIL); d.line([p(.52, .24), p(.86, .24)], stroke="grey"); d.line([p(.52, .38), p(.78, .38)], stroke="grey")
    d.poly([p(.52, .52), p(.86, .52), p(.86, .7), p(.52, .7)], fill="hi", width=DETAIL)
laptop(d, -8, 2, content=on_laptop)
cable(d, [p0, p1, p2], color="paper", width=11); cable(d, [p0, p1, p2], color="light", width=SIGNAL * 1.4, cls="wire"); cable(d, [p0, p1, p2], color="hi", width=SIGNAL * 1.4, cls="flow")
d.ox, d.oy, d.s = 556, 74, 8.6
def live(d, x, y, z, size):
    (ox, oy), (ux, uy), (vx, vy) = d.at((x, y, z)), d.at((x + size, y, z)), d.at((x, y + size, z))
    d.raw(f'<image id="live" width="128" height="128" preserveAspectRatio="none" transform="matrix({(ux - ox) / 128:.5f} {(uy - oy) / 128:.5f} {(vx - ox) / 128:.5f} {(vy - oy) / 128:.5f} {ox:.2f} {oy:.2f})"/>')
s3_mini_pro(d, 0, 0, screen=live)
stage = d.svg("css", background=False, extra=' id="stage" role="img" aria-label="A laptop joined to the board by a USB cable. The board shows the chosen scene."')

scenes = []
for name, line, draw in SCENES:
    t = Drawing(240, 150, (120, 10), 5.2); t.box(0, 0, 0, 24, 24, 1.6); draw(t, 1.5, 1.5, 1.6, 21)
    scenes.append({"name": name, "line": line, "art": t.svg("css", background=False, extra=' aria-hidden="true"'), "live": "data:image/webp;base64," + b64((HERE / f"previews/{name.lower()}.webp").read_bytes())})
data = {"boot": [{"address": a, "data": pack(x)} for a, x in boot], "app": pack(app), "size": len(app), "md5": hashlib.md5(app).hexdigest(), "older": OLDER,
        "glyphs": GLYPHS, "gap": GAP, "scenes": scenes}
html = (HERE / "src/page.html").read_text()
for tag, text in {"/*CSS*/": (HERE / "src/page.css").read_text(), "<!--STAGE-->": stage, "/*ESPTOOL*/": (HERE / "vendor/esptool-s3.js").read_text(),
                  "/*DATA*/": "const DATA=" + json.dumps(data).replace("</", "<\\/") + ";", "/*APP*/": (HERE / "src/app.js").read_text()}.items():
    assert html.count(tag) == 1, tag; html = html.replace(tag, text)
(ROOT / "docs/index.html").write_text(html); (ROOT / "docs/licenses.txt").write_text((HERE / "vendor/licenses.txt").read_text())
print(f"app {len(app)} bytes  md5 {data['md5']}\ndocs/index.html  {len(html) / 1e6:.2f} MB")
