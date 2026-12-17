"""Parse t5_recoil.sh output: per run, client start/end y, peak 0.5 s speed (server copy), max server-client gap."""
import re, sys
L = open(sys.argv[1]).read().splitlines()
runs = {}
for l in L:
    m = re.search(r'SAMPLE (\w+) t=([\d.]+) client srv \((-?\d+), (-?\d+), (-?\d+)\) \| cli \((-?\d+), (-?\d+), (-?\d+)\) gap ([\d.]+)(?: \| server srv \((-?\d+), (-?\d+), (-?\d+)\))?', l)
    if m:
        runs.setdefault(m.group(1), []).append((float(m.group(2)), int(m.group(4)), int(m.group(7)), float(m.group(9)), m.group(11)))
for k, v in runs.items():
    sp = []
    for i in range(len(v)):
        for j in range(i + 1, len(v)):
            if v[j][0] - v[i][0] >= 0.5:
                sp.append((v[j][1] - v[i][1]) / (v[j][0] - v[i][0]))
                break
    print('%-7s samples %d client y %d -> %d (moved %d cm), peak speed %.0f cm/s, max srv-cli gap %.1f cm, host y %s -> %s' % (
        k, len(v), v[0][1], v[-1][1], v[-1][1] - v[0][1], max(sp) if sp else 0, max(x[3] for x in v), v[0][4], v[-1][4]))
print('corrections:', len([l for l in L if 'Error for' in l]))
