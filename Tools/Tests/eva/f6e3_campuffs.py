"""Particles near the client camera from one fx.DumpParticleData window, in the camera frame.
python f6e3_campuffs.py <log> <from_line> "<cx cy cz pitch yaw>" -> life, age, ahead/right/up cm, horizontal angle."""
import sys, math, re, subprocess
log, start, cam = sys.argv[1], sys.argv[2], sys.argv[3]
cx, cy, cz, cp, cyw = map(float, cam.split())
cp, cyw = math.radians(cp), math.radians(cyw)
f = (math.cos(cp) * math.cos(cyw), math.cos(cp) * math.sin(cyw), math.sin(cp))
r = (-math.sin(cyw), math.cos(cyw), 0.0)
u = (r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0])
out = subprocess.run([sys.executable, __file__.replace('f6e3_campuffs.py', 'f6e3_pdump.py'), log, start], capture_output=True, text=True).stdout
for l in out.splitlines():
    m = re.search(r'X: ([-\d.e]+) Y: ([-\d.e]+) Z: ([-\d.e]+)', l)
    g = re.search(r'life (\S+) .* age (\S+)', l)
    if not m:
        continue
    p = [float(m.group(i)) for i in (1, 2, 3)]
    dv = [p[i] - (cx, cy, cz)[i] for i in range(3)]
    if sum(x * x for x in dv) > 150 ** 2:
        continue
    a = sum(dv[i] * f[i] for i in range(3)); b = sum(dv[i] * r[i] for i in range(3)); c = sum(dv[i] * u[i] for i in range(3))
    print('life %s age %s ahead %6.1f right %6.1f up %6.1f horiz %+6.1f deg%s' % (g.group(1) if g else '?', g.group(2) if g else '?', a, b, c,
          math.degrees(math.atan2(b, a)), '  IN VIEW' if a > 0 and abs(math.degrees(math.atan2(b, a))) < 45 else ''))
