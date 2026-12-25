"""montage.py OUT.png DIR [cols] [step] — tile the PPM frames of a host run (2x scale)."""
import sys, glob
from PIL import Image
out, d = sys.argv[1], sys.argv[2]
cols = int(sys.argv[3]) if len(sys.argv) > 3 else 6
step = int(sys.argv[4]) if len(sys.argv) > 4 else 1
fs = sorted(glob.glob(d + "/*.ppm"))[::step]
ims = [Image.open(f).resize((256, 256), Image.NEAREST) for f in fs]
rows = (len(ims) + cols - 1) // cols
W = Image.new("RGB", (cols * 260, rows * 260), (255, 255, 255))
for i, im in enumerate(ims): W.paste(im, ((i % cols) * 260, (i // cols) * 260))
W.save(out)
print(len(ims), "frames")
