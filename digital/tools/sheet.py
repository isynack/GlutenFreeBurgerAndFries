"""Turn PPM frames from `frames` into 4x PNGs, and optionally a contact sheet.

usage: sheet.py frame_*.ppm              -> frame_*.png
       sheet.py --sheet out.png frame_*.ppm   (3 columns, half size)
"""
import sys
from PIL import Image

args = sys.argv[1:]
sheet = None
if args and args[0] == "--sheet":
    sheet, args = args[1], args[2:]
ims = []
for f in args:
    im = Image.open(f).convert("RGB")
    big = im.resize((im.width * 4, im.height * 4), Image.NEAREST)
    big.save(f.replace(".ppm", ".png"))
    ims.append(big.resize((im.width * 2, im.height * 2)))
if sheet and ims:
    w, h = ims[0].size
    rows = (len(ims) + 2) // 3
    out = Image.new("RGB", (w * 3, h * rows))
    for i, im in enumerate(ims):
        out.paste(im, ((i % 3) * w, (i // 3) * h))
    out.save(sheet)
