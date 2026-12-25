"""Summarise a v5.settle CSV: motion start (speed > 20), settle time from start (< 8 for good), speed peaks (local maxima
over 60 cm/s with a dip below half between them = separate flops). Usage: settle_peaks.py <csv>..."""
import csv, sys
for path in sys.argv[1:]:
    rows = [(float(r[0]), float(r[1]), float(r[2])) for r in csv.reader(open(path)) if r and r[0][0].isdigit()]
    start = next((t for t, s, z in rows if s > 20), None)
    if start is None:
        print(path, 'no motion'); continue
    last = max((t for t, s, z in rows if s >= 8), default=start)
    peaks, cur, low = [], None, True
    for t, s, z in rows:
        if s > 60 and low:
            cur = [t, s]; peaks.append(cur); low = False
        elif cur and not low and s > cur[1]:
            cur[0], cur[1] = t, s
        if cur and s < cur[1] * 0.35:
            low = True
    print('%s: start %.2f, settled %.2f s after start, pelvis end z %.1f, flops %s' % (path.split('/')[-1], start, last - start,
          rows[-1][2], ', '.join('%.2fs %.0fcm/s' % (p[0] - start, p[1]) for p in peaks)))
