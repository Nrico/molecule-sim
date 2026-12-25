"""Grab screens from the board: python3 capture.py PORT OUTDIR "go 0 0" name [wait] ..."""
import sys, time, serial, struct, zlib, os

def png(path, px, scale=3):
    w = h = 128 * scale
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        for x in range(w):
            v = px[(y // scale) * 128 + x // scale]
            raw += bytes(((v >> 11) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31))
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
                           chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))

def grab(s):
    s.reset_input_buffer(); s.write(b"dump\n")
    rows, on = [], False
    t0 = time.time()
    while time.time() - t0 < 10:
        l = s.readline().decode(errors="ignore").strip()
        if l == "FB_BEGIN": on = True; continue
        if l == "FB_END": break
        if on and len(l) == 512: rows.append(l)
    return [int(r[i:i + 4], 16) for r in rows for i in range(0, 512, 4)]

port, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
s = serial.Serial(port, 115200, timeout=2)
time.sleep(0.5)
args = sys.argv[3:]
i = 0
while i < len(args):
    cmd, name, wait = args[i], args[i + 1], float(args[i + 2])
    i += 3
    for c in cmd.split(";"):
        if c: s.write((c + "\n").encode()); time.sleep(0.1)
    time.sleep(wait)
    px = grab(s)
    if len(px) == 16384:
        png(os.path.join(out, name + ".png"), px); print("ok", name)
    else:
        print("fail", name, len(px))
s.write(b"info\n"); time.sleep(0.3); print(s.read(s.in_waiting).decode(errors="ignore"))
