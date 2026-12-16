# Compact view of [F2] SMP lines: python f2_smp.py <log> <start_line> <tag> [fields]
import re, sys
log, start, tag = sys.argv[1], int(sys.argv[2]), sys.argv[3]
for i, l in enumerate(open(log, encoding='utf-8', errors='replace')):
    if i + 1 < start or ('SMP %s ' % tag) not in l:
        continue
    t = re.search(r'SMP \S+\s+([\d.]+)s', l).group(1)
    cam = re.search(r'cam\(rel/abs\) (\S+) (\S+)', l)
    crates = re.findall(r'(C-0\d|CART) \(([-\d]+),([-\d]+),([-\d]+)\) v(\d+) (\w+) g(\d+)', l)
    pls = re.findall(r'(\w) srv\(([-\d]+),([-\d]+),([-\d]+)\) v\(([-\d]+),([-\d]+),?([-\d]*)\) loc\(([-\d]+),([-\d]+),([-\d]+)\) gap(\d+)(?: gview\(Y([-\d]+) P([-\d]+)\))?( grav s\(([-\d.]+),([-\d.]+),([-\d.]+)\) c\([-\d.,]+\) camUp.grav ([-\d.]+) cam\(P([-\d]+) Y([-\d]+) R([-\d]+)\) mode (\S+))?', l)
    cs = ' '.join('%s(%s,%s,%s)v%s%s g%s' % (c[0][-2:] if c[0] != 'CART' else 'CA', c[1], c[2], c[3], c[4], c[5], c[6]) for c in crates)
    ps = ' '.join('%s(%s,%s,%s)gap%s%s' % (p[0], p[1], p[2], p[3], p[10], (' gv(%s,%s) g(%s,%s) up%s %s' % (p[11], p[12], p[14], p[16], p[17], p[21][5:9])) if p[13] else '') for p in pls)
    print('%5s %s | %s | %s' % (t, cam.group(1) + ' ' + cam.group(2) if cam else '', cs, ps))
