"""Max simultaneous instances of a sound across the au.DumpActiveSounds dumps after a log line:
python f6e3_dumpcount.py <log> <from_line> <sound> -> 'max N in one dump, seen in K dumps'."""
import sys
log, start, snd = sys.argv[1], int(sys.argv[2]), sys.argv[3]
best, seen, cur, ind = 0, 0, 0, False
for l in open(log, encoding='utf-8', errors='replace').read().splitlines()[start - 1:]:
    if 'Active Sound Count:' in l:
        best, seen, cur = max(best, cur), seen + (1 if cur else 0), 0
    elif 'LogAudio: Display: ' + snd + ' (' in l:
        cur += 1
best, seen = max(best, cur), seen + (1 if cur else 0)
print('%s: max %d in one dump, seen in %d dumps' % (snd, best, seen))
