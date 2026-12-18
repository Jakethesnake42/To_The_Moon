"""Stage 11 lag check: reads the ST lines (s11.mon) between two log line numbers and, for the client's own pawn in the
client world (client1: crew ..._C_0 is the host there; the client's pawn is the one that is not the host's), reports the
largest frame-to-frame jump beyond the speed it had (a snap), and the client-vs-server gap for the same pawn.
Usage: python s11_trackjump.py <log> <from_line> <pawn suffix in client world> <pawn suffix in server world>"""
import re, sys
log, start, cpawn, spawn = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
DT = float(sys.argv[5]) if len(sys.argv) > 5 else 0.12  # the sample interval (s), with a little slack
lines = open(log, encoding='utf-8', errors='replace').read().splitlines()[start - 1:]
pat = re.compile(r'(server|client1?): crew (\S+) \((-?\d+), (-?\d+), (-?\d+)\) v (\d+) (\S+)')
blocks, cur = [], None
for l in lines:
    if '[S11] ST ' in l:
        cur = {}
        blocks.append(cur)
        continue
    m = pat.search(l)
    if m and cur is not None:
        cur[(m.group(1), m.group(2))] = (float(m.group(3)), float(m.group(4)), float(m.group(5)), float(m.group(6)), m.group(7))
worst, gaps, prev = (0, None), [], None
for i, b in enumerate(blocks):
    c = next((v for k, v in b.items() if k[0].startswith('client') and k[1].endswith(cpawn)), None)
    s = next((v for k, v in b.items() if k[0] == 'server' and k[1].endswith(spawn)), None)
    if c and s:
        gaps.append(((c[0]-s[0])**2 + (c[1]-s[1])**2 + (c[2]-s[2])**2) ** 0.5)
    if c and prev:
        step = ((c[0]-prev[0])**2 + (c[1]-prev[1])**2 + (c[2]-prev[2])**2) ** 0.5
        excess = step - max(c[3], prev[3]) * DT
        if excess > worst[0]:
            worst = (excess, (i, prev[:3], c[:3], step, prev[3], c[3], prev[4], c[4]))
    prev = c
print('blocks %d; client-vs-server gap max %.0f cm, mean %.0f cm' % (len(blocks), max(gaps) if gaps else -1, sum(gaps)/len(gaps) if gaps else -1))
print('worst step beyond speed: %.0f cm %s' % worst)
