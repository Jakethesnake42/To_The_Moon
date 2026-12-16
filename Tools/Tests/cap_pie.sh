#!/bin/bash
# Capture both PIE windows to Saved/Screenshots/CargoBoarding/<prefix>_server.png / _client1.png (+ side-by-side Saved/TestBridge/v.png).
cd /c/Users/Mulli/Projects/To_the_Moon
powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Tests/capture_pie_windows.ps1 -OutDir Saved/Screenshots/CargoBoarding -Prefix "$1" | tr -d '\r'
python - "$1" <<'PY'
import sys
from PIL import Image
d='C:/Users/Mulli/Projects/To_the_Moon/Saved/Screenshots/CargoBoarding/'
ims=[Image.open(d+sys.argv[1]+'_%s.png'%t) for t in ('server','client1')]
h=max(i.height for i in ims); W=sum(i.width for i in ims)
sh=Image.new('RGB',(W,h)); x=0
for i in ims: sh.paste(i,(x,0)); x+=i.width
sh.thumbnail((1600,1600)); sh.save('C:/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/v.png')
PY
