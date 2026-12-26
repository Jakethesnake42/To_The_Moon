"""Off-state lamp: the ring's pixels found in a lit (green) capture of the same framing, measured in the off capture.
  python r3_offstats.py <lit.png> <off.png> x0 y0 x1 y1   -> brightest pure 3x3 block and the median, on the ring mask"""
import sys
import colorsys
from PIL import Image
lit = Image.open(sys.argv[1]).convert('RGB').load(); off = Image.open(sys.argv[2]).convert('RGB').load()
x0, y0, x1, y1 = (int(v) for v in sys.argv[3:7])
def ring(p):
    h, s, v = colorsys.rgb_to_hsv(*[c / 255 for c in p]); return 100 <= h * 360 <= 200 and s > 0.3
mask = set((x, y) for y in range(y0, y1) for x in range(x0, x1) if ring(lit[x, y]))
vals = sorted((off[x, y] for x, y in mask), key=lambda p: max(p))
best = None
for x, y in mask:
    if all((x + dx, y + dy) in mask for dx in (-1, 0, 1) for dy in (-1, 0, 1)):
        m = [sum(off[x + dx, y + dy][i] for dx in (-1, 0, 1) for dy in (-1, 0, 1)) / 9.0 for i in range(3)]
        if best is None or max(m) > max(best[2]):
            best = (x, y, m)
md = vals[len(vals) // 2]
print('%s: %d ring px | brightest block at (%d,%d) (%.0f,%.0f,%.0f) max %.0f | median (%d,%d,%d)' % (sys.argv[2].split('/')[-1], len(mask), best[0], best[1], best[2][0], best[2][1], best[2][2], max(best[2]), md[0], md[1], md[2]))
