#!/bin/bash
# F3 damage-zone PIE test helpers (source me). Builds on f1_lib.sh. Shots: Saved/Screenshots/F3/test/<prefix>_server|client1|both.png
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f1_lib.sh
P="import cargo_driver as d, pf_driver as p, f1, f3t"
loadf3t() { loadf1; $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx'); import importlib, f3t; importlib.reload(f3t)"; sleep 0.5; $S/bridge_runpy.sh C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_cleanticks.py 10 >/dev/null; }
snap() { py "f3t.snap('$1')"; sleep 0.4; }
stat() { py "f3t.status('$1')"; sleep 0.3; }
f3log() { tail -n +$1 $LOG | grep -a "\[F3\]\|\[Damage\]\|LogShipDamage\|\[Ship\]\|Hull\|ShipRepairs\|Ship repairs" | sed 's/^\[[^]]*\]\[[^]]*\]//' | cut -c1-${2:-400}; }
cap3() { # cap3 <prefix>: both PIE windows side by side (preview Saved/TestBridge/v.png)
  cd /c/Users/Mulli/Projects/To_the_Moon
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Tests/capture_pie_windows.ps1 -OutDir Saved/Screenshots/F3/test -Prefix "$1" | tr -d '\r' >/dev/null
  python - "$1" <<'PY'
import sys
from PIL import Image
d='C:/Users/Mulli/Projects/To_the_Moon/Saved/Screenshots/F3/test/'
ims=[Image.open(d+sys.argv[1]+'_%s.png'%t) for t in ('server','client1')]
h=max(i.height for i in ims); W=sum(i.width for i in ims)
sh=Image.new('RGB',(W,h)); x=0
for i in ims: sh.paste(i,(x,0)); x+=i.width
sh.save(d+sys.argv[1]+'_both.png')
sh.thumbnail((1600,1600)); sh.save('C:/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/v.png')
print(d+sys.argv[1]+'_both.png')
PY
}
