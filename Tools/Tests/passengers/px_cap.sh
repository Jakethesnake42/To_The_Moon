#!/bin/bash
# Capture both PIE windows to Saved/Shots/Passengers/<prefix>_server.png / _client1.png and a side-by-side <prefix>_both.png
# (preview copy at Saved/TestBridge/v.png, 1600 px wide). Usage: px_cap.sh <prefix>
cd /c/Users/Mulli/Projects/To_the_Moon
powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Tests/capture_pie_windows.ps1 -OutDir Saved/Shots/Passengers -Prefix "$1" | tr -d '\r'
python - "$1" <<'PY'
import sys
from PIL import Image
d='C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Passengers/'
ims=[Image.open(d+sys.argv[1]+'_%s.png'%t) for t in ('server','client1')]
h=max(i.height for i in ims); W=sum(i.width for i in ims)
sh=Image.new('RGB',(W,h)); x=0
for i in ims: sh.paste(i,(x,0)); x+=i.width
sh.save(d+sys.argv[1]+'_both.png')
sh.thumbnail((1600,1600)); sh.save('C:/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/v.png')
PY
