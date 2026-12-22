#!/bin/bash
# Dome terminal T1 test helpers (source me): shore/s13_lib.sh (bridge, py, mark, waitlog, since, loads13), earth/e6_lib.sh
# (pie, stoppie, e6pre), dock/f7.py and dome/dome_t1.py. capd <name>: every PIE window to Saved/Shots/DomeT1/<name>_*.png
# plus <name>_grid.png. t <py>: runs Python with d, p, px, s13, f7, t (dome_t1) imported.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1; source earth/e6_lib.sh
T1S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/DomeT1; mkdir -p $T1S
loadt1() {
  e6pre; loads13 >/dev/null
  $B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('dock','dome') if 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x not in sys.path]; import importlib, f7, dome_t1; importlib.reload(f7); importlib.reload(dome_t1)" >/dev/null; sleep 0.5
}
T1Q="import cargo_driver as d, pf_driver as p, px, s13, f7, dome_t1 as t, unreal"
t() { $B "@py|$T1Q; $1" >/dev/null; sleep ${2:-0.6}; }
capd() {
  ( cd /c/Users/Mulli/Projects/To_the_Moon && powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Tests/capture_pie_windows.ps1 -OutDir Saved/Shots/DomeT1 -Prefix "$1" >/dev/null )
  python - "$1" <<'PY'
import sys, os
from PIL import Image
d = 'C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/DomeT1/'
ims = [Image.open(d + sys.argv[1] + '_%s.png' % t) for t in ('server', 'client1') if os.path.exists(d + sys.argv[1] + '_%s.png' % t)]
if ims:
    w = sum(i.width for i in ims); h = max(i.height for i in ims)
    g = Image.new('RGB', (w, h)); x = 0
    for i in ims:
        g.paste(i, (x, 0)); x += i.width
    g.save(d + sys.argv[1] + '_grid.png')
PY
  echo "SHOT $1 $(mark)"
}
# tlog <mark>: the T1 test lines since the mark
tlog() { tail -n +$1 $LOG | grep -a "\[T1T\]\|\[F7T\]\|\[Dock\] Phase\|LATCHED\|Arrival distance\|Exterior:\|Phase [0-9]*/[0-9]*:\|Shore\|PktLag\|Error\|error" | grep -av "Bridge\]\|PaxShoreStatus" | cut -c12-24,30-420; }
