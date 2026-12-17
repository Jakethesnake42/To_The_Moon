#!/bin/bash
# F3 round 3 visual-check helpers (source me). PIE standalone 1600x900 in Lvl_PassengerRun / Lvl_CargoRun, live zone
# actors (no scratch level). Shots: Saved/Shots/F3/round3/<name>.png + <name>_grey.png (viewport crop).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f1_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx/f3_lib.sh
OUT=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F3/round3
mkdir -p $OUT
loadr3() { $B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('','fx')]; import importlib, f3v, f3r3; importlib.reload(f3v); importlib.reload(f3r3)"; sleep 0.8; }
r3() { $B "@py|import f3r3, f3v; $1"; sleep ${2:-0.6}; }
last() { tail -n ${1:-3} $OB; }
# burst <name> <n>: n quick shots <name>_k (sparks loop every 0.6-3 s, so pick the frames that caught a burst)
burst() { for k in $(seq 1 $2); do shot $1_$k >/dev/null; done; }
# sparkscore <name> <n> <x0> <y0> <x1> <y1>: per shot, count spark-like pixels (bright white or orange, not the cyan glow)
sparkscore() { python - "$OUT" "$@" <<'PY'
import sys
from PIL import Image
d, n, k, x0, y0, x1, y1 = sys.argv[1], sys.argv[2], int(sys.argv[3]), *map(int, sys.argv[4:8])
for i in range(1, k + 1):
    im = Image.open('%s/%s_%d.png' % (d, n, i)).convert('RGB').crop((x0, y0, x1, y1))
    w = o = 0
    for r, g, b in im.get_flattened_data() if hasattr(im, 'get_flattened_data') else im.getdata():
        if r > 225 and g > 215 and b > 170 and r >= b: w += 1
        elif r > 200 and 70 < g < 190 and b < 110: o += 1
    print('%s_%d white %d orange %d' % (n, i, w, o))
PY
}
