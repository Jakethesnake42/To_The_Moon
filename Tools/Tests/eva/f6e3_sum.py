"""Summarize f6e3.watch lines from the PIE log: per tag and machine, the nozzle sets seen and the jet sounds seen
(first frame each appeared). Usage: python f6e3_sum.py <log> <from_line> <tag> [<tag> ...]"""
import re, sys
log, start, tags = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
lines = open(log, encoding='utf-8', errors='replace').read().splitlines()[start - 1:]
for t in tags:
    for m in ('server', 'client'):
        noz, snd = [], []
        for l in lines:
            g = re.search(r'\[F6E3\] %s W f(\d+) %s: .*?on \[([^\]]*)\].*snd \[([^\]]*)\]' % (re.escape(t), m), l)
            if not g:
                continue
            f, on, s = g.group(1), g.group(2), g.group(3)
            if on and on not in [x[1] for x in noz]:
                noz.append((f, on))
            for x in [y.strip() for y in s.split(',') if y.strip()]:
                if x not in [z[1] for z in snd]:
                    snd.append((f, x))
        print('%-10s %-6s nozzles: %s' % (t, m, ' / '.join('f%s [%s]' % x for x in noz) or '-'))
        print('%-10s %-6s sounds : %s' % (t, m, ' / '.join('f%s %s' % x for x in snd) or '-'))
