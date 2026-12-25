"""Rising edges of a sound in f6e3.watch lines: python f6e3_edges.py <log> <from_line> <tag> <sound>. Prints per machine
the log times the sound appeared (a new instance = it was absent in that machine's previous line)."""
import re, sys
log, start, tag, snd = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
prev, out = {}, {'server': [], 'client': []}
for l in open(log, encoding='utf-8', errors='replace').read().splitlines()[start - 1:]:
    g = re.search(r'^\[[\d.]+-(\d+)\.(\d+)\.(\d+):(\d+)\].*\[F6E3\] %s W f\d+ (server|client): .*snd \[([^\]]*)\]' % re.escape(tag), l)
    if not g:
        continue
    t = int(g.group(1)) * 3600 + int(g.group(2)) * 60 + int(g.group(3)) + int(g.group(4)) / 1000.0
    m, has = g.group(5), (snd in g.group(6))
    if has and not prev.get(m):
        out[m].append(t)
    prev[m] = has
for m, ts in out.items():
    gaps = ['%.2f' % (b - a) for a, b in zip(ts, ts[1:])]
    print('%s %s %s: %d starts, gaps %s' % (tag, snd, m, len(ts), ' '.join(gaps)))
