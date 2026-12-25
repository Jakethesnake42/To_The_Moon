# python v3_stats.py <csv>: how the watcher's view follows the target's camera: gap (cm, deg), frame steps, and jitter
# (second differences of position, and pitch/yaw direction flips) on the watcher vs the target's own camera
import csv, math, sys
r = [{k: float(v) for k, v in x.items()} for x in csv.DictReader(open(sys.argv[1]))]
r = [x for x in r if (x['wx'] or x['wy']) and x['t'] >= (float(sys.argv[2]) if len(sys.argv) > 2 else 0.0)]
def ang(a, b): return (a - b + 180) % 360 - 180
gap = [math.dist((x['wx'], x['wy'], x['wz']), (x['tx'], x['ty'], x['tz'])) for x in r]
def steps(p): return [math.dist([r[i+1][p+k] for k in 'xyz'], [r[i][p+k] for k in 'xyz']) for i in range(len(r)-1)]
def jerk(p):  # second difference of position per frame, cm
    return [math.dist([r[i+1][p+k] - 2*r[i][p+k] + r[i-1][p+k] for k in 'xyz'], (0, 0, 0)) for i in range(1, len(r)-1)]
def flips(k):
    d = [ang(r[i+1][k], r[i][k]) for i in range(len(r)-1)]
    return sum(1 for i in range(len(d)-1) if d[i] * d[i+1] < 0 and abs(d[i]) > 0.3 and abs(d[i+1]) > 0.3)
def pstep(k): return max(abs(ang(r[i+1][k], r[i][k])) for i in range(len(r)-1))
print('%d frames; watcher-target gap mean %.0f max %.0f cm; pitch gap max %.1f deg' % (len(r), sum(gap)/len(gap), max(gap), max(abs(ang(x['wp'], x['tp'])) for x in r)))
print('watcher: step max %.0f cm, jerk max %.1f cm, pitch step max %.2f deg, pitch flips %d, yaw flips %d' % (max(steps('w')), max(jerk('w')), pstep('wp'), flips('wp'), flips('wyaw')))
print('target : step max %.0f cm, jerk max %.1f cm, pitch step max %.2f deg, pitch flips %d, yaw flips %d' % (max(steps('t')), max(jerk('t')), pstep('tp'), flips('tp'), flips('tyaw')))
