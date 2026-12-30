#!/usr/bin/env python3
"""Menu art. make_art.py COVER TITLE_FRAMES_DIR OUT_DIR

COVER: the US box, 512 px wide (libretro-thumbnails, Super Nintendo, "Lufia II - Rise of the Sinistrals (USA)").
TITLE_FRAMES_DIR: shots of the title screen from the PC test build with no buttons pressed
(-shots 8040,8100,...,9180). The island turns behind the logo, so what stays the same in all of them is the logo.
Writes icon.png (48x48, Maxim and the logo from the cover) and banner.png (256x128, the logo cut out)."""
import glob, sys
import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage as nd

cover, frames, out = sys.argv[1:4]
c = Image.open(cover).convert("RGB")
c.paste((0, 0, 0), (0, 300, 512, 364))       # the rating and the console name
c.crop((10, 6, 342, 338)).resize((48, 48), Image.LANCZOS).filter(ImageFilter.UnsharpMask(0.7, 90, 0)).save(f"{out}/icon.png")

a = np.stack([np.asarray(Image.open(f).convert("RGB")) for f in sorted(glob.glob(frames + "/*.ppm"))])
sea = a[0][2, 2]
still = (a == a[0]).all(3).all(0)
mask = still & (np.abs(a[0].astype(int) - sea).sum(2) > 0)
lab, n = nd.label(mask, np.ones((3, 3)))
size = np.bincount(lab.ravel()); mask &= size[lab] > 20
mask = nd.binary_closing(np.pad(mask, 4), iterations=1)[4:-4, 4:-4]
ys, xs = np.nonzero(mask); box = (xs.min(), ys.min(), xs.max() + 1, ys.max() + 1)
face = Image.fromarray(a[0]).crop(box); solid = Image.fromarray((mask * 255).astype("uint8")).crop(box)

# Drawn at 4x: a dark outline, a side running down and right, the face, a shadow.
S, W, H = 4, 1024, 512
k = min(112 * S / face.height, 240 * S / face.width)
size = (round(face.width * k), round(face.height * k))
face = face.resize(size, Image.LANCZOS).convert("RGBA")
solid = solid.resize(size, Image.LANCZOS).filter(ImageFilter.GaussianBlur(1.6)).point(lambda v: max(0, min(255, (v - 95) * 4)))
face.putalpha(solid)
x, y, depth = (W - size[0]) // 2 - 5, (H - size[1]) // 2 - 6, 10
canvas = Image.new("RGBA", (W, H))
shadow = Image.new("L", (W, H)); shadow.paste(solid.point(lambda v: v * 170 // 255), (x + depth + 6, y + depth + 8))
canvas.putalpha(shadow.filter(ImageFilter.GaussianBlur(8)))
fat = Image.new("L", (size[0] + 16, size[1] + 16)); fat.paste(solid, (8, 8)); fat = fat.filter(ImageFilter.MaxFilter(9))
for d in range(depth, -1, -1):
    canvas.paste(Image.new("RGBA", fat.size, (14, 14, 48, 255)), (x + d - 8, y + d - 8), fat)
canvas.alpha_composite(face, (x, y))
canvas.resize((256, 128), Image.LANCZOS).save(f"{out}/banner.png")
