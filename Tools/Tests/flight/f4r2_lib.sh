#!/bin/bash
# F4 round 2 (fix round) helpers: f4_lib.sh with captures into Saved/Shots/F4/round2.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f4_lib.sh
SHROUND=${SHROUND:-round2}   # export SHROUND=round3 to capture into Saved/Shots/F4/round3
SH=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F4/$SHROUND
mkdir -p $SH
cap() { # cap <name>: both PIE windows into round2/<name>_{server,client1,both}.png (+ Saved/TestBridge/v.png preview)
  cd /c/Users/Mulli/Projects/To_the_Moon
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Tests/capture_pie_windows.ps1 -OutDir Saved/Shots/F4/$SHROUND -Prefix "$1" | tr -d '\r' | tail -2
  python - "$1" "$SHROUND" <<'PY'
import sys
from PIL import Image
d='C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F4/%s/' % sys.argv[2]
ims=[Image.open(d+sys.argv[1]+'_%s.png'%t) for t in ('server','client1')]
h=max(i.height for i in ims); W=sum(i.width for i in ims)
sh=Image.new('RGB',(W,h)); x=0
for i in ims: sh.paste(i,(x,0)); x+=i.width
sh.save(d+sys.argv[1]+'_both.png')
sh.thumbnail((1800,1800)); sh.save('C:/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/v.png')
PY
}
