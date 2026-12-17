"""Rim check on a PIE capture with the glass hidden (brief must-fix 3): python f4r3_rim.py <shot.png> x0 y0 x1 y1
Per rock blob (grey > 25, 20 px or larger): outline pixels (1-2 px in) whose interior 4-7 px further in is dark
(shade side, mean < 110) vs those interior shade pixels. Pass: shade-side rim >= space + 60 and >= shade + 40, no rim
pixel >= 245. Space = median grey of the non-rock pixels in the box."""
import sys
from collections import deque
from PIL import Image
im = Image.open(sys.argv[1]).convert('L'); x0, y0, x1, y1 = [int(v) for v in sys.argv[2:6]]
px = im.load(); seen = set(); rows = []
bg = sorted(px[x, y] for y in range(y0, y1, 3) for x in range(x0, x1, 3) if px[x, y] <= 25)
space = bg[len(bg) // 2] if bg else 0
for y in range(y0, y1):
    for x in range(x0, x1):
        if px[x, y] <= 25 or (x, y) in seen:
            continue
        q = deque([(x, y)]); seen.add((x, y)); b = []
        while q:
            a, c = q.popleft(); b.append((a, c))
            for da, dc in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                e, f = a + da, c + dc
                if x0 <= e < x1 and y0 <= f < y1 and (e, f) not in seen and px[e, f] > 25:
                    seen.add((e, f)); q.append((e, f))
        xs = [p[0] for p in b]; ys = [p[1] for p in b]
        if max(xs) - min(xs) < 20 and max(ys) - min(ys) < 20:
            continue
        s = set(b); cx = sum(xs) / len(xs); cy = sum(ys) / len(ys)
        def depth(p):
            for r in range(1, 8):
                if any((p[0] + dx * r, p[1] + dy * r) not in s for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                    return r
            return 8
        rim, shade = [], []
        for p in b:
            if depth(p) in (1, 2):
                dx, dy = cx - p[0], cy - p[1]; n = max(1e-6, (dx * dx + dy * dy) ** 0.5); dx /= n; dy /= n
                ins = [px[int(p[0] + dx * k), int(p[1] + dy * k)] for k in range(4, 8) if (int(p[0] + dx * k), int(p[1] + dy * k)) in s]
                if ins and sum(ins) / len(ins) < 110:
                    rim.append(px[p]); shade += ins
        if len(rim) < 8:
            continue
        rim.sort(); shade.sort()
        r50 = rim[len(rim) // 2]; s50 = shade[len(shade) // 2]
        ok = r50 >= space + 60 and r50 >= s50 + 40 and rim[-1] < 245
        rows.append('  rock (%d,%d) %dx%d: shade-side rim p50 %d max %d (n %d) | own shade p50 %d | space %d -> %s' % (
            min(xs), min(ys), max(xs) - min(xs), max(ys) - min(ys), r50, rim[-1], len(rim), s50, space, 'PASS' if ok else 'fail'))
print(sys.argv[1].split('/')[-1]); print('\n'.join(rows))
