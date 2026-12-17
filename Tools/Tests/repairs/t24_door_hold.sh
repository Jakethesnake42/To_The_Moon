#!/bin/bash
# F5 test 24 (B4 retest): Cruise, cargo door popped. The host holds the extinguisher out at the doorway facing out
# (must stay in hand), then lets go of it past the door line (lost, one 250 fee). Then holds crate C-01 out the same way
# (not lost while held) and brings it back in. SKIPTOOL=1: crate part only.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight; source f4_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs/f5_lib.sh
M=$(mark); echo "MARK $M"
$B "server|NavField template" "server|ShipRepairAll"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2
py "d.teleport('server',45,-1478,-100); d.teleport('client',-60,-1380,-90)"; sleep 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
py "p.use('client','FD_PilotSeat')"; sleep 2
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60; sleep 1
$B "server|DoorPop"; sleep 2
if [ -z "$SKIPTOOL" ]; then
TOOL="e=[t for t in f5.tools('server','Extinguisher') if not t.is_on_hook()]; e=e[0] if e else None"
py "d.teleport('server', 60, -560, 90)"; sleep 1; $B "server|RepairGive Extinguisher"; sleep 0.8
py "d.set_view('server', 0.0, 90.0); d.walk('server', 60, -470)"; sleep 3
for k in 1 2 3; do py "$TOOL; f5.log('HOLD %d host %s tool %s lost %s' % ($k, f5._fmt(d.pawn('server').get_actor_location()), f5._fmt(e.get_actor_location()) if e else '-', e.is_lost() if e else '-'))"; sleep 1.5; done
cap5 b4_tool_at_door >/dev/null; cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight
N=$(mark); py "f5.grab('server')"; sleep 3
py "$TOOL; f5.log('AFTER RELEASE tool %s lost %s' % (f5._fmt(e.get_actor_location()) if e else '-', e.is_lost() if e else '-'))"; sleep 2
since $N "out of the cargo door\|lost (\|Fee recorded\|released\|AFTER" | grep -v "Bridge\]" | cut -c30-220
fi
# crate (C-04 Heavy sits at (80,-650) after CargoToHold: stand clear of it)
py "d.teleport('server', 140, -600, 90)"; sleep 1
py "f5.put('C-01', 140, -530, 60)"; sleep 1.5
py "d.look_at('server', (140.0, -530.0, 45.0))"; sleep 0.3; py "f5.grab('server')"; sleep 1
py "d.set_view('server', 0.0, 90.0); d.walk('server', 140, -470)"; sleep 3
CR="c=[c for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.CargoCrate) if 'Small' in c.get_class().get_name()][0]"
for k in 1 2 3; do py "$CR; f5.log('CRATE %d host %s crate %s' % ($k, f5._fmt(d.pawn('server').get_actor_location()), f5._fmt(c.get_actor_location())))"; sleep 1.5; done
cap5 b4_crate_at_door >/dev/null; cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight
py "d.walk('server', 140, -600, backwards=True)"; sleep 3; py "f5.grab('server')"; sleep 1
py "$CR; f5.log('CRATE back at %s' % f5._fmt(c.get_actor_location()))"; sleep 0.5
since $M "out of the cargo door\|lost (\|Fee recorded\|Lost overboard\|HOLD\|CRATE\|\[Grab\]" | grep -v "Bridge\]" | cut -c30-220
