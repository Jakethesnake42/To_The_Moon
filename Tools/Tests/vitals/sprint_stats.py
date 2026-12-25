# python sprint_stats.py <csv>: the blackout row (half height < 60), the speed before it, the server/client slide after, the lowest camera
import csv, math, sys
r = [{k: float(v) for k, v in x.items()} for x in csv.DictReader(open(sys.argv[1]))]
ib = next(i for i in range(len(r)) if r[i]['halfh'] < 60)
sp = [math.hypot(r[i+1]['scx']-r[i]['scx'], r[i+1]['scy']-r[i]['scy'])/(r[i+1]['t']-r[i]['t']+1e-9) for i in range(max(0,ib-15), ib)]
end = len(r)-1
d = lambda a, b, p: math.hypot(r[b][p+'x']-r[a][p+'x'], r[b][p+'y']-r[a][p+'y'])
print('blackout t %.2f, speed before %.0f cm/s, server slide %.0f cm, client slide %.0f cm, camera lowest z %.1f (floor 35), head z end %.0f'
      % (r[ib]['t'], sum(sp)/len(sp), d(ib, end, 'sc'), d(ib, end, 'cc'), min(x['camz'] for x in r[ib:]), r[end]['headz']))
