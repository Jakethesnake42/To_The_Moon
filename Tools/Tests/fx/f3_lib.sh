#!/bin/bash
# F3 visual-check helpers (source me). PIE standalone (or the host window) in the scratch copy made by f3_scratch.py
# with the F3X_* actors from f3_place.py. Shots go to Saved/Screenshots/F3/<name>.png (+ _grey.png), cropped to the
# viewport (the PIE window capture has a 53 px title bar and 5 px borders at 1600x900).
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests
B=$S/bridge_send.sh
OUT=/c/Users/Mulli/Projects/To_the_Moon/Saved/Screenshots/F3
OB=/c/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/outbox.txt
mkdir -p $OUT
loadf3() { $B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('','fx')]; import importlib, f3v; importlib.reload(f3v)"; sleep 0.8; }
f3() { $B "@py|import f3v; $1"; sleep ${2:-0.6}; }
# shot <name>: capture the PIE window, crop to the viewport, save colour + grey
shot() {
  powershell -NoProfile -ExecutionPolicy Bypass -File $S/capture_pie_windows.ps1 -OutDir "$(cygpath -w $OUT)" -Prefix _raw >/dev/null
  python - "$(cygpath -m $OUT)" "$1" <<'PY'
import sys, glob
from PIL import Image
d, n = sys.argv[1], sys.argv[2]
src = sorted(glob.glob(d + '/_raw_*.png'))[0]
im = Image.open(src).convert('RGB')
W, H = im.size
im = im.crop((5, 53, W - 4, H - 4))
im.save(d + '/' + n + '.png'); im.convert('L').save(d + '/' + n + '_grey.png')
print(d + '/' + n + '.png', im.size)
PY
}
