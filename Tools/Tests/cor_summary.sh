#!/bin/bash
# Summarise move corrections (<300 cm), trusted positions, clamps and grab speed limits in ToTheMoon.log since a line number.
L=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
tail -n +$1 $L | python -c "
import sys,re
c=[];t=[];cl=0;lim=0
for l in sys.stdin:
    m=re.search(r'\*\*\* Server: Error for \S+ at Time=\S+ is (\S+)',l)
    if m:
        v=float(m.group(1));
        if v<300: c.append(v)
    m=re.search(r'trusted client position near physics bodies \(error ([\d.]+)',l)
    if m: t.append(float(m.group(1)))
    if 'clamped to' in l: cl+=1
    if 'limited to' in l: lim+=1
big=[x for x in c if x>5]
print('CORR server-side n=%d max=%.1f >5cm=%d | TRUSTED n=%d max=%.1f | CLAMPED %d | LIMITED %d' % (len(c), max(c) if c else 0, len(big), len(t), max(t) if t else 0, cl, lim))
"
