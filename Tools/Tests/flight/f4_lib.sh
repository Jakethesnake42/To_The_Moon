#!/bin/bash
# Shared helpers for the F4 asteroid field / radar tests (source me). Builds on f2_lib.sh.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
SH=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F4
cap4() { # cap4 <name>: both PIE windows into Saved/Shots/F4/<name>_{server,client1,both}.png (+ v.png preview)
  cd /c/Users/Mulli/Projects/To_the_Moon
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Tests/capture_pie_windows.ps1 -OutDir Saved/Shots/F4 -Prefix "$1" | tr -d '\r' | tail -2
  python - "$1" <<'PY'
import sys
from PIL import Image
d='C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F4/'
ims=[Image.open(d+sys.argv[1]+'_%s.png'%t) for t in ('server','client1')]
h=max(i.height for i in ims); W=sum(i.width for i in ims)
sh=Image.new('RGB',(W,h)); x=0
for i in ims: sh.paste(i,(x,0)); x+=i.width
sh.save(d+sys.argv[1]+'_both.png')
sh.thumbnail((1800,1800)); sh.save('C:/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/v.png')
PY
}
grey() { # grey <file under SH>: writes <file>_Gray.png
  python -c "import sys; from PIL import Image; p=sys.argv[1]; Image.open(p).convert('L').save(p[:-4]+'_Gray.png')" "$SH/$1"
}
P="import cargo_driver as d, pf_driver as p, f1, f2, f4"
loadf4() { $B "@py|import importlib, f4; importlib.reload(f4)"; sleep 0.4; }
