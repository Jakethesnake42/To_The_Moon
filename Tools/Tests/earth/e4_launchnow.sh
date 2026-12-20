#!/bin/bash
# Earth launch E4 run 4 (2P PIE on Lvl_CargoRun already running, lag set): LaunchNow during the AUTO taxi with the gyro
# off and the cart unclamped (both armed at off-block): each roll consequence bills once (at the takeoff), not twice.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
$B "@py|import sys; p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/earth'; sys.path.insert(0,p) if p not in sys.path else None" >/dev/null
Q="import importlib, e1t, pf_driver as p, cargo_driver as d"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
# The driver's key-up tick can be gone after a PIE restart (keys then stay held): release, clear, re-register
$B "@py|import cargo_driver as d; [unreal.SystemLibrary.execute_console_command(d.pc(n),'Input.-key %s' % k,d.pc(n)) for (_,n,k) in list(d._keys)]; d._keys.clear(); h=d._handle[0]; (unreal.unregister_slate_post_tick_callback(h) if h is not None else None); d._handle[0]=None; d.install()" >/dev/null; sleep 0.5
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -40, -2720, -90)" 0.8
q "p.aim('server','PF_GyroToggle')" 1.0
q "p.use('server','PF_GyroToggle')" 1.5
q "d.stop('server'); p.go('server','PF_CartBay')" 1.2
q "p.use('server','PF_CartBay',1.4)" 2.5
$B "server|ChecklistStatus"; sleep 0.8
# MODE=now: LaunchNow in Pre-flight Checks (no key, no taxi); MODE=next: the key, then MissionNext 20 s into the taxi
K=$(mark)
if [ "${MODE:-now}" = "now" ]; then
  L=$(mark); $B "server|LaunchNow"
else
  q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
  q "d.teleport('server', -95, -2700, -90)" 0.8
  q "p.aim('server','PF_LaunchKey')" 1.2
  q "p.use('server','PF_LaunchKey',4.0)" 0.3
  waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 1
  q "d.teleport('server', 0, -2300, -90)" 0.6
  q "d.teleport('server', 60, -1380, -90)" 0.8
  sleep 20
  L=$(mark); $B "server|MissionNext"
fi
waitlog $L "Phase.*Cruise" 60 >/dev/null; sleep 6
$B "server|MissionStatus"; sleep 1
echo "== log"; tail -n +$M $LOG | grep -a "\[Nav\] Takeoff\|\[Nav\] Taxi\|Roll consequences\|Rough\|Cart\|cart\|Fee recorded\|LaunchNow\|Checklist\|  [A-Z]* *:\|Fee\|fee" | grep -av "Bridge\]" | cut -c12-24,30-300 | head -60
echo "DONE $(mark)"
