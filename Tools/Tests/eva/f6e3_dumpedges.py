"""Starts of a sound across per-frame au.DumpActiveSounds dumps (one device: the active PIE window's):
python f6e3_dumpedges.py <log> <from_line> <sound> -> the count and the log times of each new instance (count went up)."""
import re, sys
log, start, snd = sys.argv[1], int(sys.argv[2]), sys.argv[3]
prev, cur, t, starts = 0, None, None, []
def close():
    global prev
    if cur is not None:
        if cur > prev:
            starts.extend([t] * (cur - prev))
        prev = cur
for l in open(log, encoding='utf-8', errors='replace').read().splitlines()[start - 1:]:
    if 'Active Sound Count:' in l:
        close()
        g = re.match(r'\[[\d.]+-(\d+)\.(\d+)\.(\d+):(\d+)\]', l)
        t = int(g.group(1)) * 3600 + int(g.group(2)) * 60 + int(g.group(3)) + int(g.group(4)) / 1000.0 if g else 0
        cur = 0
    elif cur is not None and ('LogAudio: Display: ' + snd + ' (') in l:
        cur += 1
close()
print('%s: %d starts, at +%s s' % (snd, len(starts), ' '.join('%.2f' % (x - starts[0]) for x in starts)))
