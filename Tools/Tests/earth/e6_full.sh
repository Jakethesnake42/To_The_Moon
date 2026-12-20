#!/bin/bash
# Earth launch E6 case A (Lvl_CargoRun, PIE with 2-4 players already running, lag set): one full Earth cargo run, gate to
# payout. client = pilot (seat, AUTO), host turns the launch key then stands on the flight deck, client2 in the cabin,
# client3 in the hold. e6t watches every machine from the roll (white-out pops, gear hide altitude, altitude back-steps,
# server hitches); e6t.sync compares crates and players against the server at the roll, climb, swap, Cruise and dock.
# stat unit on the host on the roll and at the swap. Then CargoToZone All + SignDelivery, the payout's NET line.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1; source earth/e6_lib.sh
e6pre
SFX=${SFX:-}
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 0.5
q "'client2' in d.pcs() and d.teleport('client2', 60, -2100, -90)" 0.3
q "'client3' in d.pcs() and d.teleport('client3', -60, -1000, 90)" 0.5
$B "server|CargoToHold All"; sleep 2; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
q "d.stop('client'); d.teleport('client', 0, -2300, -90)" 0.6
q "d.teleport('client', -58, -2620, -90)" 0.8
q "p.use('client', 'FD_PilotSeat')" 2.5
q "d.set_view('client', -5, -90)" 0.3
q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -95, -2700, -90)" 0.8
q "p.aim('server','PF_LaunchKey')" 1.2
cap4 e6A_gate$SFX
K=$(mark)
q "p.use('server','PF_LaunchKey',4.0)" 4.6
waitlog $K "Off-block\|off-block" 15 >/dev/null
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', 55, -2660, -90); d.set_view('server', 2, -92)" 0.8
sleep 10; cap4 e6A_taxi$SFX
H=$(waitlog $K "StoppedAtHoldShort\|CrossedHoldShort" 120 >/dev/null; mark); cap4 e6A_holdshort$SFX
R=$(waitlog $K "Takeoff: throttle up" 120 >/dev/null; mark); echo "ROLL $R"
q "e6t.run(420, 0.25)" 0.3
$B "server|stat unit" >/dev/null; sleep 5
cap4 e6A_roll_statunit$SFX
q "e6t.sync('roll')" 0.3
waitlog $R "LIFT-OFF" 40 >/dev/null
G=$(waitlog $R "EVENT server gear shown True -> False" 30 >/dev/null; mark); cap4 e6A_gear_up$SFX
sleep 2; q "e6t.sync('climb')" 0.3
waitlog $R "cloud deck (Punch)" 40 >/dev/null; sleep 1.0; cap4 e6A_white_mid$SFX
W=$(waitlog $R "The swap under the white-out" 40 >/dev/null; mark); cap4 e6A_swap_statunit$SFX
sleep 2.5; cap4 e6A_after_swap$SFX
$B "server|stat none" >/dev/null
q "e6t.sync('after swap')" 0.3
C=$(waitlog $R "Phase 4/9: Cruise" 60 >/dev/null; mark); sleep 10; cap4 e6A_cruise$SFX; q "e6t.sync('cruise')" 0.3
waitlog $C "Arrival distance reached" 240 >/dev/null; echo "ARRIVE $(mark)"; $B "server|DockAuto clean" >/dev/null
waitlog $C "Phase Turnaround -> BackIn" 90 >/dev/null; sleep 3; cap4 e6A_backin$SFX; q "e6t.sync('back-in')" 0.3
D=$(waitlog $C "Phase 7/9" 150 >/dev/null; mark); sleep 3; cap4 e6A_docked$SFX; q "e6t.sync('docked')" 0.3
q "e6t.stop()" 0.5
$B "server|CargoToZone All"; sleep 2.5; $B "server|SignDelivery"; sleep 6
cap4 e6A_payout$SFX
echo "== log"; tail -n +$K $LOG | grep -a "Arrival\|LATCHED\|Taxi event\|Taxi done\|\[Nav\] Takeoff\|\[Sky\]\|booster\|Phase [0-9]\|Fee recorded\|NET\|E6T\] \(RUN\|EVENT\|POP\|BACK\|CLEAR\|SUM\|SYNC\|HITCH\|ERR\)\|Gear\|gear" | grep -av "Bridge\]" | cut -c12-24,30-330 | head -90
echo "== stat"; tail -n +$R $LOG | grep -a "Frame:\|GPU:\|Draws" | head -4
echo "DONE $(mark)"
