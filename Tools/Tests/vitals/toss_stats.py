# python toss_stats.py <csv> "<carrier x> <carrier y>": the body (server copy) after it leaves the shoulder: where it first
# touches down (z < 100), where it rests, the slide between them, the time to rest, and the client copy's last gap
import csv, math, sys
r = [{k: float(v) for k, v in x.items()} for x in csv.DictReader(open(sys.argv[1]))]
cx, cy = map(float, sys.argv[2].split())
d = lambda x, p='sc': math.hypot(x[p + 'x'] - cx, x[p + 'y'] - cy)
i0 = next((i for i in range(len(r)) if r[i]['scz'] < 150), None)
if i0 is None: sys.exit('never left the shoulder')
it = next((i for i in range(i0, len(r)) if r[i]['scz'] < 100), len(r) - 1)
end = r[-1]
ir = next((i for i in range(it, len(r)) if all(math.hypot(r[j]['scx'] - end['scx'], r[j]['scy'] - end['scy']) < 2 for j in range(i, len(r)))), len(r) - 1)
print('release t %.2f at %.0f cm; touchdown t %.2f at %.0f cm; rest t %.2f at %.0f cm from the carrier; slide after touchdown %.0f cm; client copy at rest %.0f cm from the server copy'
      % (r[i0]['t'], d(r[i0]), r[it]['t'], d(r[it]), r[ir]['t'], d(end), math.hypot(end['scx'] - r[it]['scx'], end['scy'] - r[it]['scy']),
         math.dist((end['scx'], end['scy'], end['scz']), (end['ccx'], end['ccy'], end['ccz']))))
