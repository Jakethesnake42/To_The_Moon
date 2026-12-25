# python body_stats.py <csv>: per body, the path length, the largest frame step and jerk (second difference), and
# how many frames reverse direction (jitter) while it moves faster than 20 cm/s
import csv, math, sys, collections
B = collections.defaultdict(list)
for r in csv.DictReader(open(sys.argv[1])):
    B[r['name']].append((float(r['t']), float(r['x']), float(r['y']), float(r['z'])))
for n, p in B.items():
    if len(p) < 3: continue
    st = [math.dist(p[i+1][1:], p[i][1:]) for i in range(len(p)-1)]
    jk = [math.dist([p[i+1][k] - 2*p[i][k] + p[i-1][k] for k in (1,2,3)], (0,0,0)) for i in range(1, len(p)-1)]
    rev = 0
    for i in range(1, len(p)-1):
        a = [p[i][k]-p[i-1][k] for k in (1,2,3)]; b = [p[i+1][k]-p[i][k] for k in (1,2,3)]
        dt = max(p[i][0]-p[i-1][0], 1e-3)
        if math.hypot(*a)/dt > 20 and sum(x*y for x, y in zip(a, b)) < 0: rev += 1
    print('%s: %d frames, path %.0f cm, step max %.1f cm, jerk max %.1f cm, reversals %d, end (%.0f, %.0f, %.0f)' % (
        n, len(p), sum(st), max(st), max(jk), rev, p[-1][1], p[-1][2], p[-1][3]))
