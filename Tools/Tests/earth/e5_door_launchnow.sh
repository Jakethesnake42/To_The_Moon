#!/bin/bash
# E5 door label recheck (Lvl_CargoRun, 2P PIE running, lag set): the cargo door unlatched and opened at the gate, then
# LaunchNow from the gate. Expected: the door bills once as "Cargo door open in flight" (not "on the takeoff roll").
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
$B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('earth','preflight','mixed','shore','passengers') if 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x not in sys.path]" >/dev/null
$B "@py|import cargo_driver as d; [unreal.SystemLibrary.execute_console_command(d.pc(n),'Input.-key %s' % k,d.pc(n)) for (_,n,k) in list(d._keys)]; d._keys.clear(); h=d._handle[0]; (unreal.unregister_slate_post_tick_callback(h) if h is not None else None); d._handle[0]=None; d.install()" >/dev/null; sleep 0.5
Q="import importlib, pf_driver as p, cargo_driver as d"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
q "d.stop('server'); p.go('server','PF_DoorLatch')" 1.2
q "p.use('server','PF_DoorLatch',1.9)" 2.8
q "d.stop('server'); p.go('server','PF_DoorButton_Inside')" 1.2
q "p.use('server','PF_DoorButton_Inside',0.2)" 4
q "d.stop('server'); d.teleport('server', 60, -1900, 90)" 0.8
$B "server|ChecklistStatus"; sleep 0.8
L=$(mark); echo "LAUNCHNOW $L"; $B "server|LaunchNow"
waitlog $L "Phase.*Cruise" 40 >/dev/null; sleep 12
$B "server|MissionStatus"; sleep 1
echo "== log"; tail -n +$M $LOG | grep -a "Door\|door\|DOOR\|Roll consequences\|Fee recorded\|got away\|Phase [0-9]\|  Fee\|LaunchNow" | grep -av "Bridge\]\|Phases:\|Use (local)" | cut -c12-24,30-260 | head -40
echo "DONE $(mark)"
