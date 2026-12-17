"""Score a burst of shots for live particles: per frame, count pixels that differ from the per-pixel median of the
burst by more than 60 levels (any channel), inside a box. usage: python f3r3_sparkdiff.py <dir> <name> <n> x0 y0 x1 y1
(Pillow only; samples every 2nd pixel)."""
import sys
from PIL import Image
d, n, k = sys.argv[1], sys.argv[2], int(sys.argv[3])
x0, y0, x1, y1 = map(int, sys.argv[4:8])
fr = [Image.open('%s/%s_%d.png' % (d, n, i)).convert('RGB').crop((x0, y0, x1, y1)) for i in range(1, k + 1)]
W, H = fr[0].size
px = [f.load() for f in fr]
cnt = [0] * k
org = [0] * k
for y in range(0, H, 2):
    for x in range(0, W, 2):
        vals = [p[x, y] for p in px]
        med = [sorted(v[c] for v in vals)[k // 2] for c in range(3)]
        for i, v in enumerate(vals):
            if max(abs(v[c] - med[c]) for c in range(3)) > 60:
                cnt[i] += 1
                if v[0] > 180 and v[1] < 190 and v[2] < 120:
                    org[i] += 1
for i in range(k):
    print('%s_%d changed %d (orange-ish %d)' % (n, i + 1, cnt[i], org[i]))
