"""python wave_parse.py <log> <from_line> [tag]: per machine, each sound wave seen by v5.wavewatch, first and last time (s)."""
import re, sys, collections
log, start = sys.argv[1], int(sys.argv[2]); tag = sys.argv[3] if len(sys.argv) > 3 else None
seen = collections.OrderedDict(); cur = None
for l in open(log, encoding='utf-8', errors='replace').read().splitlines()[start - 1:]:
    m = re.search(r'WAVES (\S+) (\S+) ([\d.]+)', l)
    if m and (tag is None or m.group(1) == tag):
        cur = (m.group(2), float(m.group(3))); continue
    if 'Total:' in l:
        cur = None; continue
    if cur and ']' in l and 'LogConsoleManager' not in l and 'Cmd:' not in l:
        body = l.split(']', 2)[-1].strip()
        names = re.findall(r'(SFX_\w+|SW_\w+|S_\w+|\b[A-Z][A-Za-z0-9]+_[A-Za-z0-9_]+)', body)
        for n in names[:1] or [body[:60]]:
            k = (cur[0], n)
            seen.setdefault(k, [cur[1], cur[1]])[1] = cur[1]
for (mach, n), (a, b) in seen.items():
    print('%-7s %-40s %.2f .. %.2f s' % (mach, n, a, b))
