#!/bin/bash
# F5 inside-repairs test helpers (source me). Builds on f2_lib.sh (bridge, log, mark/since/waitlog, py).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
SH=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F5
mkdir -p $SH
P="import cargo_driver as d, pf_driver as p, f1, f2, f5"
loadf5() { loadf2; $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs'); import importlib, f5; importlib.reload(f5)"; sleep 0.5; }
cap5() { # cap5 <name>: both PIE windows into Saved/Shots/F5/<name>_{server,client1,both}.png (+ v.png preview)
  cd /c/Users/Mulli/Projects/To_the_Moon
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Tests/capture_pie_windows.ps1 -OutDir Saved/Shots/F5 -Prefix "$1" | tr -d '\r' | tail -1
  python - "$1" <<'PY'
import sys
from PIL import Image
d='C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F5/'
ims=[Image.open(d+sys.argv[1]+'_%s.png'%t) for t in ('server','client1')]
h=max(i.height for i in ims); W=sum(i.width for i in ims)
sh=Image.new('RGB',(W,h)); x=0
for i in ims: sh.paste(i,(x,0)); x+=i.width
sh.save(d+sys.argv[1]+'_both.png')
sh.thumbnail((1800,1800)); sh.save('C:/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/v.png')
PY
}
grey5() { python -c "import sys; from PIL import Image; p=sys.argv[1]; Image.open(p).convert('L').save(p[:-4]+'_Gray.png')" "$SH/$1"; }
rs() { local m=$(mark); $B "server|RepairStatus server"; sleep 0.6; tail -n +$m $LOG | grep -a "LogShipRepair: \|RepairPhys |" | grep -v "\[Repair\]" | cut -c40-300; }
rlog() { tail -n +$1 $LOG | grep -a "\[Repair\]\|\[Leak\]\|\[RepairPhys\]\|\[Move\].*shove\|\[F5\]\|Lost overboard\|ShipDamage\]\|\[Damage\]" | cut -c30-330; }
