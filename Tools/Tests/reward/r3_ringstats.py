"""Ring body colour in a lamp capture: every pixel of the ring's hue in a box, sorted by grey; prints the count,
the median, the 75th and 90th percentile, and the brightest pure 3x3 block is r3_sample.py's job.
  python r3_ringstats.py <png> x0 y0 x1 y1 <g|r|any>"""
import sys
import colorsys
from PIL import Image
f = sys.argv[1]; x0, y0, x1, y1 = (int(v) for v in sys.argv[2:6]); mode = sys.argv[6]
im = Image.open(f).convert('RGB'); px = im.load(); ring = []
for y in range(y0, y1):
    for x in range(x0, x1):
        p = px[x, y]; h, s, v = colorsys.rgb_to_hsv(*[c / 255 for c in p]); h *= 360
        if (mode == 'g' and 100 <= h <= 200 and s > 0.3) or (mode == 'r' and (h >= 330 or h <= 20) and s > 0.3) or mode == 'any':
            ring.append(p)
ring.sort(key=lambda p: 0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2]); n = len(ring)
def q(a): p = ring[min(n - 1, int(n * a))]; g = 0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2]; h, s, v = colorsys.rgb_to_hsv(*[c / 255 for c in p]); return '(%d,%d,%d) grey %.0f hue %.0f sat %.2f' % (p[0], p[1], p[2], g, h * 360, s)
print('%s: %d px | median %s | p75 %s | p90 %s' % (f.split('/')[-1], n, q(0.5), q(0.75), q(0.9)))
