"""Particles per emitter from one fx.DumpParticleData window: python f6e3_pdump.py <log> <from_line> [emitter-regex]
Prints, per emitter block, each particle's Age, Position, Previous.Position delta and Scale."""
import re, sys
log, start = sys.argv[1], int(sys.argv[2]); flt = re.compile(sys.argv[3] if len(sys.argv) > 3 else '.')
em = None; n = 0
for l in open(log, encoding='utf-8', errors='replace').read().splitlines()[start - 1:]:
    g = re.search(r'Tick \[ ([^\]]*) \] =', l)
    if g and 'END OF' not in l:
        em = g.group(1).split('/')[-1].split('.')[-1] if flt.search(g.group(1)) else None
        continue
    if 'END OF' in l:
        em = None; continue
    if em and '| Age(' in l and n < 2000:
        def v(k):
            m = re.search(r'\| %s\(([^)]*)\)' % re.escape(k), l)
            return m.group(1).strip() if m else '-'
        p = [float(x) for x in re.findall(r'[-\d.]+', v('Position'))] if v('Position') != '-' else None
        q = [float(x) for x in re.findall(r'[-\d.]+', v('Previous.Position'))] if v('Previous.Position') != '-' else None
        dl = sum((a - b) ** 2 for a, b in zip(p, q)) ** 0.5 if p and q else -1
        print('life %-6s %-26s age %-9s pos %-40s step %.3f scale %s' % (v('Lifetime'), em, v('Age'), v('Position'), dl, v('Scale').split(' Y')[0]))
        n += 1
