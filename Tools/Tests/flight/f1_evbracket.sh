#!/bin/bash
# Exposure bracket: mean luma of the server and client PIE views at auto exposure and at fixed EV100 values.
# Usage: f1_evbracket.sh <tag> "<ev list>"   (pose the cameras first). Prints one line per EV.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight; source f1_lib.sh
EXP=C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage12/s12r_exposure.py
for ev in None $2; do
  $B "@py|p='$EXP'; exec(compile(open(p).read(), p, 'exec'), {'EV': $ev, 'unreal': unreal, 'out': out})" >/dev/null
  sleep 3
  ./f1_cap.sh "ev_$1_$ev" >/dev/null
  python - "ev_$1_$ev" <<'PY'
import sys
from PIL import Image
d='C:/Users/Mulli/Projects/To_the_Moon/Saved/Screenshots/F1/'
r=[]
for t in ('server','client1'):
    im=Image.open(d+sys.argv[1]+'_%s.png'%t).convert('L'); w,h=im.size
    im=im.crop((10,200,w-10,h-10))   # skip title bar and HUD text
    px=im.get_flattened_data() if hasattr(im,'get_flattened_data') else im.getdata()
    px=list(px); r.append('%s mean %.1f' % (t, sum(px)/len(px)))
print(sys.argv[1], ' | '.join(r))
PY
done
$B "@py|p='$EXP'; exec(compile(open(p).read(), p, 'exec'), {'EV': None, 'unreal': unreal, 'out': out})" >/dev/null
