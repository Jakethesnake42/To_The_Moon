# python carry_stats.py <csv>: while carried (client capsule z > 150), the client camera z range, the head's distance from
# the client capsule, the biggest one-frame head and camera steps, and the lift rise time (capsule z 90 -> 180)
import csv, math, sys
r = [{k: float(v) for k, v in x.items()} for x in csv.DictReader(open(sys.argv[1]))]
c = [x for x in r if x['ccz'] > 150]
if not c: sys.exit('never carried')
dist = lambda x: math.dist((x['headx'], x['heady'], x['headz']), (x['ccx'], x['ccy'], x['ccz']))
steps = lambda k: max(math.dist([c[i+1][k+a] for a in 'xyz'], [c[i][k+a] for a in 'xyz']) for i in range(len(c)-1))
t0 = next(x['t'] for x in r if x['ccz'] > 90); t1 = next(x['t'] for x in r if x['ccz'] > 180)
print('carried %.1f s: client cam z %.0f..%.0f, head-capsule %.0f..%.0f cm, head step max %.0f cm, cam step max %.0f cm, lift rise %.2f s'
      % (c[-1]['t']-c[0]['t'], min(x['camz'] for x in c), max(x['camz'] for x in c), min(map(dist, c)), max(map(dist, c)),
         steps('head'), steps('cam'), t1-t0))
