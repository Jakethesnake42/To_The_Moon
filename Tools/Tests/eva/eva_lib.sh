#!/bin/bash
# F6a EVA test helpers (source me). Builds on f5_lib.sh (bridge B, LOG, mark/since/waitlog/corr, py, the F5 helpers).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs/f5_lib.sh
SH=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F6a
mkdir -p $SH
P="import cargo_driver as d, pf_driver as p, f1, f2, f5, f6"
loadf6() { loadf5; $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva'); import importlib, f6; importlib.reload(f6)"; sleep 0.5; }
cap6() { # cap6 <name>: both PIE windows into Saved/Shots/F6a/<name>_{server,client1,both}.png
  cd /c/Users/Mulli/Projects/To_the_Moon
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Tests/capture_pie_windows.ps1 -OutDir Saved/Shots/F6a -Prefix "$1" | tr -d '\r' | tail -1
  python - "$1" <<'PY'
import sys
from PIL import Image
d='C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F6a/'
ims=[Image.open(d+sys.argv[1]+'_%s.png'%t) for t in ('server','client1')]
h=max(i.height for i in ims); W=sum(i.width for i in ims)
sh=Image.new('RGB',(W,h)); x=0
for i in ims: sh.paste(i,(x,0)); x+=i.width
sh.save(d+sys.argv[1]+'_both.png')
sh.thumbnail((1800,1800)); sh.save('C:/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/v.png')
PY
}
grey6() { python -c "import sys; from PIL import Image; p=sys.argv[1]; Image.open(p).convert('L').save(p[:-4]+'_Gray.png')" "$SH/$1"; }
es() { local m=$(mark); $B "$1|EvaStatus ${2:-}"; sleep 0.8; tail -n +$m $LOG | grep -a "LogEVA\|\[EVA\]" | cut -c40-300; }
elog() { tail -n +$1 $LOG | grep -a "\[EVA\]\|LogEVA\|\[F6\]\|Lost overboard\|Hauled\|refused\|\[Ship\]" | grep -v "Bridge\]" | cut -c30-330; }
# into Cruise with AUTO on: cargo run, both aboard (host aft, client by the airlock), launched
cruise() {
  local m=$(mark)
  $B "server|NavField off"; sleep 0.3
  $B "server|MissionStart Cargo"; sleep 1.5
  py "d.teleport('server',60,-1380,-90); d.teleport('client',-60,-560,180)"; sleep 1
  $B "server|CargoToHold All"; sleep 1.5
  $B "server|ReadyToLaunch"; sleep 1.5
  $B "server|PreflightAllDone"; sleep 1.5
  $B "server|CheckSign All"; sleep 1
  $B "server|LaunchNow"
  waitlog $m "Cruise leg" 60
}
# a fresh mission in Cruise, manual at throttle 0 (about 100 s of Flight at 40 m/s), felt motion calm, client outside
# by a rail (EvaOut: suited, clipped on reel 1, hatch open). OUTSIDE=0 skips the EvaOut.
goout() {
  local m=$(mark)
  tail -200 $LOG | grep -a -q "Docked (docked phase)\|Phase 7/9\|Unload" && { $B "server|Depart"; sleep 3; }
  cruise
  $B "server|NavAuto off" "server|NavInput 0 0 0 0"
  waitlog $m "calm again" 30
  [ "${OUTSIDE:-1}" = "1" ] && { $B "client|EvaOut"; sleep 1.2; }
  echo "GOOUT ready (mark $m)"
}
