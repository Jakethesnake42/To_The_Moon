# Stage 17 V2: summary of a v2.sample CSV. python v2_stats.py <csv> [t_event]
# Prints per 0.25 s: S and C positions of the client pawn, speed, S-C gap, half height, head z, camera; then the biggest
# single-frame jumps of the client copy and the camera, and camera jitter (frame-to-frame direction flips) after t_event.
import csv, sys, math
rows = [{k: float(v) for k, v in r.items()} for r in csv.DictReader(open(sys.argv[1]))]
te = float(sys.argv[2]) if len(sys.argv) > 2 else 0.0
def d3(a, b, p, q): return math.sqrt(sum((a[p+k]-b[q+k])**2 for k in 'xyz'))
nxt = 0.0; prev = None
print('   t   |  S client (x,y,z)        |  C client (x,y,z)        | Cspd cm/s | S-C gap | halfh | head z | cam z')
for r in rows:
    if r['t'] >= nxt:
        spd = 0.0
        if prev: spd = d3(r, prev, 'cc', 'cc') / max(r['t']-prev['t'], 1e-3)
        print('%6.2f | %6.0f %6.0f %5.0f | %6.0f %6.0f %5.0f | %8.0f | %6.1f | %5.1f | %6.1f | %6.1f' % (r['t'], r['scx'], r['scy'], r['scz'], r['ccx'], r['ccy'], r['ccz'], spd, d3(r, r, 'sc', 'cc'), r['halfh'], r['headz'], r['camz']))
        nxt += 0.25
    prev = r
jumps = []; camj = []
for a, b in zip(rows, rows[1:]):
    dt = max(b['t']-a['t'], 1e-3)
    jumps.append((d3(b, a, 'cc', 'cc'), b['t'], dt)); camj.append((d3(b, a, 'cam', 'cam'), b['t'], dt))
jumps.sort(reverse=True); camj.sort(reverse=True)
print('biggest client-copy frame steps (cm, t, dt):', ['%.1f@%.2f/%.3f' % j for j in jumps[:6]])
print('biggest camera frame steps (cm, t, dt):', ['%.1f@%.2f/%.3f' % j for j in camj[:6]])
post = [r for r in rows if r['t'] > te + 1.0]
if len(post) > 3:
    flips = 0; tot = 0
    for a, b, c in zip(post, post[1:], post[2:]):
        for k in 'xyz':
            v1 = b['cam'+k]-a['cam'+k]; v2 = c['cam'+k]-b['cam'+k]
            if abs(v1) > 0.3 and abs(v2) > 0.3 and v1*v2 < 0: flips += 1
            tot += 1
    zs = [r['camz'] for r in post]; xs = [r['camx'] for r in post]; ys = [r['camy'] for r in post]
    print('camera after t_event+1: frames %d, direction flips >0.3cm %d, range x %.1f y %.1f z %.1f, pitch range %.1f' % (len(post), flips, max(xs)-min(xs), max(ys)-min(ys), max(zs)-min(zs), max(r['campitch'] for r in post)-min(r['campitch'] for r in post)))
