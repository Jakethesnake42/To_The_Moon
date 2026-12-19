#!/bin/bash
# Ship layout (L1-L4) test helpers (source me). Builds on eva_lib.sh. New ship (Docs/ShipLayout_Plan.md): the hold is the
# airlock, world Y -400 (rear door) .. -1600 (bulkhead A, inner door), cabin -1600 .. -2400, cockpit forward of -2415
# (cabin refit, ShipLayout_Plan section 19: was cabin to -2200, cockpit from -2215).
# Outside is Y > -400. Shots go to Saved/Shots/ShipLayout/tests/<name>_{server,client1,both}.png.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/eva_lib.sh
SH=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests
mkdir -p $SH
capl() {
  cd /c/Users/Mulli/Projects/To_the_Moon
  powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Tests/capture_pie_windows.ps1 -OutDir Saved/Shots/ShipLayout/tests -Prefix "$1" | tr -d '\r' | tail -1
  python - "$1" <<'PY'
import sys
from PIL import Image
d='C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/'
ims=[Image.open(d+sys.argv[1]+'_%s.png'%t) for t in ('server','client1')]
h=max(i.height for i in ims); W=sum(i.width for i in ims)
sh=Image.new('RGB',(W,h)); x=0
for i in ims: sh.paste(i,(x,0)); x+=i.width
sh.save(d+sys.argv[1]+'_both.png')
sh.thumbnail((1800,1800)); sh.save('C:/Users/Mulli/Projects/To_the_Moon/Saved/TestBridge/v.png')
PY
}
llog() { tail -n +$1 $LOG | grep -a "\[EVA\]\|LogEVA\|\[F6\]\|\[Ship\]\|Lost overboard\|Hauled\|\[Deck\]\|\[LT\]\|refused\|Refused\|\[Door\]\|HoldDoor\|Latch\|latch\|Copilot\|copilot\|Cockpit\|cockpit\|\[Draft\]\|Draft\|\[Leak\]\|ShipDamage\]\|\[Damage\]\|Error for" | grep -av "Bridge\]" | cut -c30-330; }
# a fresh cargo mission in Cruise: host by the cockpit door, client in the hold; AUTO on
# RUN=Passenger for a passenger run (PaxAboard + PaxSeat All)
lcruise() {
  local m=$(mark)
  $B "server|NavField ${FIELD:-off}"; sleep 0.3
  $B "server|MissionStart ${RUN:-Cargo}"; sleep 1.5
  [ "${RUN:-Cargo}" = "Passenger" ] && { $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; }
  py "d.teleport('server',60,-2100,-90); d.teleport('client',-60,-1000,90)"; sleep 1
  $B "server|CargoToHold All"; sleep 1.5
  $B "server|ReadyToLaunch"; sleep 1.5
  $B "server|PreflightAllDone"; sleep 1.5
  $B "server|CheckSign All"; sleep 1
  $B "server|LaunchNow"
  waitlog $m "Cruise leg" 60
}
# lcruise, then manual at throttle 0 with felt motion calm
lmanual() { local m=$(mark); lcruise; $B "server|NavAuto off" "server|NavInput 0 0 0 0"; waitlog $m "calm again" 30; echo "MANUAL ready (mark $m)"; }
P="import cargo_driver as d, pf_driver as p, f1, f2, f5, f6, lt"
loadlt() { loadf6; $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout'); import importlib, lt; importlib.reload(lt)"; sleep 0.5; }
