#!/bin/bash
# E4 fix recheck D2 (Lvl_CargoRun, 2P PIE running, lag set): MissionNext during the AUTO taxi with ONE item armed
# (ITEM=gyro: gyro off; ITEM=cart: cart unclamped; ITEM=door: door unlatched before off-block and opened from the inside
# button during the taxi). Expected: the roll consequence bills once at the jump (Rough ride 200 / a cart kick about 2 s
# after the jump then Runaway cart 200 / Cargo door open on the takeoff roll 300), never "got away with it".
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
ITEM=${ITEM:-gyro}
$B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('earth','preflight','mixed','shore','passengers') if 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x not in sys.path]" >/dev/null
$B "@py|import cargo_driver as d; [unreal.SystemLibrary.execute_console_command(d.pc(n),'Input.-key %s' % k,d.pc(n)) for (_,n,k) in list(d._keys)]; d._keys.clear(); h=d._handle[0]; (unreal.unregister_slate_post_tick_callback(h) if h is not None else None); d._handle[0]=None; d.install()" >/dev/null; sleep 0.5
Q="import importlib, pf_driver as p, cargo_driver as d"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M ITEM $ITEM"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
case $ITEM in
  gyro) q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
        q "d.teleport('server', -40, -2720, -90)" 0.8
        q "p.aim('server','PF_GyroToggle')" 1.0
        q "p.use('server','PF_GyroToggle')" 1.5 ;;
  cart) q "d.stop('server'); p.go('server','PF_CartBay')" 1.2
        q "p.use('server','PF_CartBay',1.4)" 2.5 ;;
  door) q "d.stop('server'); p.go('server','PF_DoorLatch')" 1.2
        q "p.use('server','PF_DoorLatch',1.9)" 2.8 ;;
esac
$B "server|ChecklistStatus"; sleep 0.8
q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -95, -2700, -90)" 0.8
q "p.aim('server','PF_LaunchKey')" 1.2
K=$(mark)
q "p.use('server','PF_LaunchKey',4.0)" 0.3
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 4
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', 60, -1380, -90)" 0.8
if [ "$ITEM" = "door" ]; then
  q "d.stop('server'); p.go('server','PF_DoorButton_Inside')" 1.2
  q "p.use('server','PF_DoorButton_Inside',0.2)" 4
  q "d.stop('server'); d.teleport('server', 60, -1900, 90)" 0.8
fi
sleep 12
L=$(mark); echo "NEXT $L"; $B "server|MissionNext"
waitlog $L "Phase.*Cruise" 40 >/dev/null; sleep 12
$B "server|MissionStatus"; sleep 1
echo "== log"; tail -n +$K $LOG | grep -a "Roll consequences\|consequence\|Fee recorded\|got away\|cart kicked\|Cart kicked\|CARGO DOOR\|Cargo door\|MissionNext\|Phase [0-9]\|Fee: \|  Fee\|Takeoff\|Lost \|left Launch" | grep -av "Bridge\]\|Phases:" | cut -c12-24,30-260 | head -40
echo "DONE $(mark)"
