#!/bin/bash
# Capture the PIE windows to Saved/Shots/Arrival/<prefix>_{server,client1[,client2]}.png and a side-by-side Saved/TestBridge/v.png.
cd /c/Users/Mulli/Projects/To_the_Moon
powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Tests/capture_pie_windows.ps1 -OutDir Saved/Shots/Arrival -Prefix "$1" | tr -d '\r'
python - "$1" <<'PY'
import sys, os
from PIL import Image
d='C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Arrival/'
ims=[Image.open(d+sys.argv[1]+'_%s.png'%t) for t in ('server','client1','client2') if os.path.exists(d+sys.argv[1]+'_%s.png'%t)]
h=max(i.height for i in ims); W=sum(i.width for i in ims)
sh=Image.new('RGB',(W,h)); x=0
for i in ims: sh.paste(i,(x,0)); x+=i.width
sh.thumbnail((1600,1600)); sh.save('C:/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/v.png')
PY
