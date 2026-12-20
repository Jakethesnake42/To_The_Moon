#!/bin/bash
# Dome terminal T2 + T3 test helpers (source me): t1_lib.sh (bridge, pie, stoppie, capd, tlog, f7, dome_t1) plus
# dome/dome_t2.py as `t2`. capt <name>: every PIE window to Saved/Shots/DomeT2/<name>_*.png plus <name>_grid.png.
# t <py>: Python with d, p, px, s13, f7, t (dome_t1), t2 (dome_t2) imported. ttlog <mark>: the test lines since mark.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dome/t1_lib.sh
T2S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/DomeT2; mkdir -p $T2S
loadt2() {
  loadt1
  $B "@py|import importlib, dome_t2; importlib.reload(dome_t2)" >/dev/null; sleep 0.3
}
T1Q="import cargo_driver as d, pf_driver as p, px, s13, f7, dome_t1 as t, dome_t2 as t2, unreal"
capt() {
  ( cd /c/Users/Mulli/Projects/To_the_Moon && powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Tests/capture_pie_windows.ps1 -OutDir Saved/Shots/DomeT2 -Prefix "$1" >/dev/null )
  python - "$1" <<'PY'
import sys, os
from PIL import Image
d = 'C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/DomeT2/'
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
ttlog() { tail -n +$1 $LOG | grep -a "\[T2T\]\|\[T1T\]\|\[F7T\]\|\[Dock\] Phase\|LATCHED\|Arrival distance\|Exterior:\|Phase [0-9]*/[0-9]*:\|FlipBoard\|DomeHorn\|NavFuel\|usage: NavFuel\|OUT OF FUEL\|Force\|PktLag\|Error\|error" | grep -av "Bridge\]\|PaxShoreStatus\|T2T\] BW " | cut -c12-24,30-420; }
