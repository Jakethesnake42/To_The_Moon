"""Parse fx.DumpParticleData output for NS_RockShatter Chunks: per tick block, particle Velocity / Position.
usage: python f4_chunkdump.py <log> <start line> [ax ay az] [cx cy cz]
  axis: the cone axis in the emitter's sim space (default 1 0 0); carry: velocity to subtract first (default 0).
Prints per block: count, speed min/max of (v - carry), angle of (v - carry) from the axis (min/mean/max, deg)."""
import math, re, sys
log, start = sys.argv[1], int(sys.argv[2])
ax = [float(x) for x in sys.argv[3:6]] if len(sys.argv) >= 6 else [1.0, 0.0, 0.0]
cv = [float(x) for x in sys.argv[6:9]] if len(sys.argv) >= 9 else [0.0, 0.0, 0.0]
n = math.sqrt(sum(a * a for a in ax)); ax = [a / n for a in ax]
V = re.compile(r'\| Velocity\(X: ([-\d.e+]+) Y: ([-\d.e+]+) Z: ([-\d.e+]+) \)')
P = re.compile(r'\| Position\(X: ([-\d.e+]+) Y: ([-\d.e+]+) Z: ([-\d.e+]+) \)')
blocks, cur = [], None
with open(log, encoding='utf-8', errors='replace') as f:
    for i, line in enumerate(f):
        if i + 1 < start:
            continue
        if 'Tick [' in line and 'RockShatter' in line and 'Chunks' in line:
            if 'END OF' in line:
                if cur is not None:
                    blocks.append(cur); cur = None
            else:
                cur = []
            continue
        if cur is not None:
            m = V.search(line)
            if m:
                p = P.search(line)
                cur.append(([float(x) for x in m.groups()], [float(x) for x in p.groups()] if p else None))
for b in blocks[:3]:
    angs, sp = [], []
    for v, p in b:
        d = [v[k] - cv[k] for k in range(3)]
        s = math.sqrt(sum(x * x for x in d)) or 1e-6
        sp.append(s)
        angs.append(math.degrees(math.acos(max(-1, min(1, sum(d[k] * ax[k] for k in range(3)) / s)))))
    if angs:
        print('block n=%d speed %.0f..%.0f cm/s, angle from axis min %.1f mean %.1f max %.1f deg' % (
            len(b), min(sp), max(sp), min(angs), sum(angs) / len(angs), max(angs)))
        vx = [sum(v[k] * ax[k] for k in range(3)) for v, p in b]
        px = [sum(p[k] * ax[k] for k in range(3)) for v, p in b if p]
        print('  outward: v.axis min %.0f max %.0f cm/s | pos.axis min %.1f max %.1f cm (sim space)' % (
            min(vx), max(vx), min(px) if px else 0, max(px) if px else 0))
        print('  sample v:', [tuple(round(x) for x in v) for v, p in b[:4]])
print('blocks found: %d' % len(blocks))
