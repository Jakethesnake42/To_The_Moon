# Offline: corrections per push segment of a ToTheMoon log (python log_segcor.py <log>).
import sys,re
f=sys.argv[1]; L=open(f,encoding='utf-8',errors='replace').read().splitlines()
seg=None; c=[]
for l in L:
    m=re.search(r'client walk to \((-?\d+), (-?\d+)\) from \((-?\d+), (-?\d+)',l)
    if m: seg=l[1:24]+' walk %s,%s from %s,%s' % m.groups(); c=[]; continue
    m=re.search(r'Server: Error for \S+ at Time=\S+ is (\S+)',l)
    if m and seg and float(m.group(1))<300: c.append(float(m.group(1)))
    m=re.search(r'FPOS (\S+) push (C-0\d) \+1s',l)
    if m and seg and 'py ok' not in l:
        print(m.group(1),m.group(2),seg[-30:],'corr n=%d max=%.0f' % (len(c),max(c) if c else 0)); seg=None
