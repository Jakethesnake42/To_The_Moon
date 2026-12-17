"""Rock facet greys in a PIE capture (glass hidden: space is black). python f4r2_rocks.py <shot.png> [x0 y0 x1 y1]
Finds connected blobs (grey > 25) at least 20 px across, skips HUD text areas you crop away with the box, and prints per
rock: size, interior grey percentiles (p10 shade side, p50, p90 lit side, max), the share of interior px above 215 / 230,
and the outline ring (pixels 1-2 px inside the edge) on the darker half vs the rock's own p10."""
import sys
from collections import deque
from PIL import Image
im = Image.open(sys.argv[1]).convert('RGB')
x0, y0, x1, y1 = [int(v) for v in sys.argv[2:6]] if len(sys.argv) >= 6 else (0, 52, im.width, im.height)
W, H = im.width, im.height
g = [[0.0] * W for _ in range(H)]
for y in range(y0, y1):
    for x in range(x0, x1):
        p = im.getpixel((x, y)); g[y][x] = 0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2]
seen = set(); rocks = []
for y in range(y0, y1):
    for x in range(x0, x1):
        if g[y][x] > 25 and (x, y) not in seen:
            q = deque([(x, y)]); seen.add((x, y)); px = []
            while q:
                a, b = q.popleft(); px.append((a, b))
                for da, db in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    c, d_ = a + da, b + db
                    if x0 <= c < x1 and y0 <= d_ < y1 and (c, d_) not in seen and g[d_][c] > 25:
                        seen.add((c, d_)); q.append((c, d_))
            xs = [p[0] for p in px]; ys = [p[1] for p in px]
            if max(xs) - min(xs) >= 20 or max(ys) - min(ys) >= 20:
                rocks.append(px)
rows = []
for px in sorted(rocks, key=len, reverse=True):
    s = set(px)
    def depth(p):
        a, b = p
        for r in (1, 2, 3):
            if any((a + da * r, b + db * r) not in s for da, db in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                return r
        return 4
    inner = [g[b][a] for a, b in px if depth((a, b)) >= 3]
    ring = [((a, b), g[b][a]) for a, b in px if depth((a, b)) == 2]
    if len(inner) < 30:
        continue
    inner.sort(); n = len(inner)
    pc = lambda f: inner[min(n - 1, int(f * n))]
    xs = [p[0] for p in px]; ys = [p[1] for p in px]
    # the rock's dark half: ring pixels whose nearest interior neighbourhood is below the median
    med = pc(0.5)
    dark_ring = sorted(v for (a, b), v in ring if v < med + 40)
    rows.append('rock bbox (%d,%d)-(%d,%d) %dx%d px: inner p10 %.0f p50 %.0f p90 %.0f max %.0f | >215 %.1f%% >230 %.1f%% | ring p50 %.0f max %.0f' % (
        min(xs), min(ys), max(xs), max(ys), max(xs) - min(xs), max(ys) - min(ys), pc(0.1), med, pc(0.9), inner[-1],
        100.0 * sum(1 for v in inner if v > 215) / n, 100.0 * sum(1 for v in inner if v > 230) / n,
        sorted(v for _, v in ring)[len(ring) // 2] if ring else 0, max(v for _, v in ring) if ring else 0))
print(sys.argv[1].split('/')[-1] + ': %d rocks >= 20 px' % len(rows))
for r in rows[:12]:
    print('  ' + r)
