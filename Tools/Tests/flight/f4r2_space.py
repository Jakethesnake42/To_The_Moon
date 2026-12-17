"""Sample empty space through the windshield: python f4r2_space.py <with_glass.png> <without_glass.png> [x0 y0 x1 y1]
Picks the 5 flattest dark 7x7 patches (same spot in both shots, no stars/rocks/text) inside the box and prints RGB/grey."""
import sys
from PIL import Image
a = Image.open(sys.argv[1]).convert('RGB'); b = Image.open(sys.argv[2]).convert('RGB')
x0, y0, x1, y1 = [int(v) for v in sys.argv[3:7]] if len(sys.argv) >= 7 else (180, 200, 470, 300)
g = lambda p: 0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2]
cands = []
for y in range(y0, y1 - 7, 4):
    for x in range(x0, x1 - 7, 4):
        pa = [a.getpixel((x + i, y + j)) for i in range(7) for j in range(7)]
        pb = [b.getpixel((x + i, y + j)) for i in range(7) for j in range(7)]
        ga = [g(p) for p in pa]; gb = [g(p) for p in pb]
        spread = max(ga) - min(ga) + max(gb) - min(gb)
        if max(ga) < 90 and max(gb) < 90:
            cands.append((spread, max(gb), x, y, pa, pb))
cands.sort()
picked = []
for c in cands:
    if all(abs(c[2] - q[2]) > 20 or abs(c[3] - q[3]) > 20 for q in picked):
        picked.append(c)
    if len(picked) == 5:
        break
mean = lambda ps: tuple(round(sum(p[k] for p in ps) / len(ps)) for k in range(3))
for c in picked:
    ma, mb = mean(c[4]), mean(c[5])
    print('patch (%d,%d): with glass RGB %s grey %.0f | without RGB %s grey %.0f' % (c[2], c[3], ma, g(ma), mb, g(mb)))
