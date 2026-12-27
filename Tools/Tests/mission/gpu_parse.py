"""Parse the last profilegpu dump (UE 5.8 box table) in a log: inclusive ms of named rows, summed over pipelines.
   python gpu_parse.py <log> <start_line> [names...]"""
import sys, re
log, start = sys.argv[1], int(sys.argv[2])
names = sys.argv[3:] or ['Scene', 'Lights', 'DirectLighting', 'ShadowDepths', 'BasePass', 'PostProcessing', 'Lumen']
lines = open(log, encoding='utf-8', errors='replace').read().splitlines()[start:]
tot = {}
for l in lines:
    if 'LogRHI' not in l or '┃' not in l:
        continue
    cells = [c.strip() for c in l.split('┃')]
    if len(cells) < 4:
        continue
    name = cells[-2]
    m = re.findall(r'([0-9.]+) ms', cells[-3])
    if not m:
        continue
    for n in names:
        if name == n:
            tot[n] = tot.get(n, 0.0) + float(m[-1])
print(' '.join('%s %.3f' % (n, tot.get(n, 0.0)) for n in names))
