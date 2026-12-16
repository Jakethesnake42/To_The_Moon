#!/bin/bash
# Shared helpers for the F2 felt-motion tests (source me). Builds on f1_lib.sh.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f1_lib.sh
P="import cargo_driver as d, pf_driver as p, f1, f2"
loadf2() { loadf1; $B "@py|import importlib, f2; importlib.reload(f2)"; sleep 0.4; $S/bridge_runpy.sh C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_cleanticks.py 10 >/dev/null; }
cap2() { # cap2 <prefix>: both PIE windows into Saved/Screenshots/F2/
  cd /c/Users/Mulli/Projects/To_the_Moon
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Tests/capture_pie_windows.ps1 -OutDir Saved/Screenshots/F2 -Prefix "$1" | tr -d '\r'
  python - "$1" <<'PY'
import sys
from PIL import Image
d='C:/Users/Mulli/Projects/To_the_Moon/Saved/Screenshots/F2/'
ims=[Image.open(d+sys.argv[1]+'_%s.png'%t) for t in ('server','client1')]
h=max(i.height for i in ims); W=sum(i.width for i in ims)
sh=Image.new('RGB',(W,h)); x=0
for i in ims: sh.paste(i,(x,0)); x+=i.width
sh.save(d+sys.argv[1]+'_both.png')
sh.thumbnail((1600,1600)); sh.save('C:/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/v.png')
PY
}
summ() { local n=$(grep -a -n "SUMMARY $1 " $LOG | tail -1 | cut -d: -f1); tail -n +$n $LOG | head -9 | grep -a "SUMMARY\|^  " | sed 's/^\[[^]]*\]\[[^]]*\]LogPython: //'; }
