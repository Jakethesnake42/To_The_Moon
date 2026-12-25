"""Sample a lamp in a PIE capture: the mean of the 3x3 block with the highest brightness inside a box.
  python r3_sample.py <png> x0 y0 x1 y1 [mode]
mode: max (default, brightest block by max channel), green (block with the most G-R), red (block with the most R-G),
      ringg / ringr / ringoff: the brightest block whose nine pixels all have the ring's hue (sat over 0.3) (green 100-200 deg, red 330-20 deg; off: any
      hue, but only blocks darker than the box's 90th percentile are skipped, so pick a box on the ring only)
Prints: x y R G B grey hue sat. The box excludes HUD text; pick it around the ring on the side away from the nozzle."""
import sys
import colorsys
from PIL import Image

f = sys.argv[1]
x0, y0, x1, y1 = (int(v) for v in sys.argv[2:6])
mode = sys.argv[6] if len(sys.argv) > 6 else 'max'
im = Image.open(f).convert('RGB')
px = im.load()
best = None
for y in range(y0 + 1, y1 - 1):
    for x in range(x0 + 1, x1 - 1):
        s = [0, 0, 0]
        pure = True
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                p = px[x + dx, y + dy]
                s[0] += p[0]; s[1] += p[1]; s[2] += p[2]
                if mode in ('ringg', 'ringr'):   # every pixel of the block on the ring: no edge blend with the hull
                    ph = colorsys.rgb_to_hsv(p[0] / 255, p[1] / 255, p[2] / 255)
                    ok = (100 <= ph[0] * 360 <= 200) if mode == 'ringg' else (ph[0] * 360 >= 330 or ph[0] * 360 <= 20)
                    pure = pure and ok and ph[1] > 0.3
        if not pure:
            continue
        m = [v / 9.0 for v in s]
        hh = colorsys.rgb_to_hsv(m[0] / 255, m[1] / 255, m[2] / 255)
        hue = hh[0] * 360
        if mode == 'ringg' and not (100 <= hue <= 200 and hh[1] > 0.15):
            continue
        if mode == 'ringr' and not ((hue >= 330 or hue <= 20) and hh[1] > 0.15):
            continue
        key = {'max': max(m), 'green': m[1] - m[0], 'red': m[0] - m[1], 'ringg': max(m), 'ringr': max(m), 'ringoff': max(m)}[mode]
        if best is None or key > best[0]:
            best = (key, x, y, m)
if best is None:
    print('%s: no block of that hue in the box' % f.split('/')[-1]); sys.exit(0)
_, x, y, m = best
h, sat, v = colorsys.rgb_to_hsv(m[0] / 255, m[1] / 255, m[2] / 255)
grey = 0.299 * m[0] + 0.587 * m[1] + 0.114 * m[2]
print('%s at (%d,%d): RGB (%.0f, %.0f, %.0f) grey %.0f hue %.0f sat %.2f' % (f.split('/')[-1], x, y, m[0], m[1], m[2], grey, h * 360, sat))
