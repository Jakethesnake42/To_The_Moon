#!/bin/bash
# The dry-tank tow (17de4a0) in 2P PIE at lag (any test level with the depot): a cargo run with LaunchNow, AUTO all the
# way, the client at the docking station; `NavFuel 0` as the docking approach starts. Expect: [Dock] OUT OF FUEL ...
# Gibby's tug tows her in (fee 400), TUG HAS CONTROL on the station (shot), the PA line on both machines, the tow to the
# gate, the turnaround and the latch, and one "Towed in: out of fuel" fee of 400. Shots to Saved/Shots/DomeT2/t3_tow_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dome/t2_lib.sh
loadt2
RUN=${RUN:-Cargo}
M=$(mark); echo "MARK $M"
$B "server|NavField off"; sleep 0.3; $B "server|MissionStart $RUN"; sleep 2
[ "$RUN" = "Cargo" ] && { $B "server|CargoToHold All"; sleep 1.5; } || { $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1; }
t "d._lookers.clear(); d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
t "d.teleport('server', -58, -2620, -90)" 0.8
t "p.use('server', 'FD_PilotSeat')" 2.5
t "d.teleport('client', 152, -1830, 90)" 0.6
t "d.look_at('client', (152, -1644, 190), keep=True)" 0.5
$B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
L=$(mark); $B "server|LaunchNow"
waitlog $L "Arrival distance reached" 400 >/dev/null; echo "ARRIVE $(mark)"; $B "server|NavFuel"; sleep 0.3; $B "server|DockAuto clean"
waitlog $L "Phase 7/10\|Phase 6/9\|Arrival (Docking)" 90 >/dev/null; sleep 1; echo "APPROACH $(mark)"
$B "server|NavFuel 0"; sleep 0.5
waitlog $L "OUT OF FUEL in the approach" 60 >/dev/null; sleep 4; capt t3_tow_tug_has_control
waitlog $L "Phase Approach -> Turnaround" 300 >/dev/null; sleep 1; capt t3_tow_gate
waitlog $L "Docking: LATCHED" 300 >/dev/null; echo "LATCHED $(mark)"; sleep 2; capt t3_tow_latched
sleep 6; $B "server|CompanyList"; sleep 1
echo "== log"; tail -n +$M $LOG | grep -a "Phase [0-9]*/[0-9]*:\|\[Dock\]\|OUT OF FUEL\|tug\|Tug\|TUG\|\[PA\]\|LATCHED\|Fee\|fee\|NavFuel\|Towed\|Error\|error" | grep -av "Bridge\]\|LogOutputDevice\|Callstack" | cut -c12-24,30-300 | head -80
echo "DONE $(mark)"
