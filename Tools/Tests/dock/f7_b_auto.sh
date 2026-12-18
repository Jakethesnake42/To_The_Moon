#!/bin/bash
# F7 run B (2P PIE, Lvl_CargoRun): AUTO all the way, nobody at the station. Expect: the AUTO approach (gate speed), the
# turnaround, the 15 s hand-off countdown, AUTO HAS CONTROL on both machines, AUTO's back-in (the rolled outcome), the
# cockpit monitor on AUTO showing DOCK, the latch timing. The client stands 2 m from the station watching the monitor
# (it must be live within 4.5 m). Then unload, sign, refuel, depart, payout: NET for an AUTO dock. SEED=N fixes the roll.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
[ -n "$SEED" ] && { $B "server|DockAuto seed $SEED"; sleep 0.5; }
py "d.teleport('server', -58, -2420, -90)"; sleep 0.5; py "p.use('server','FD_PilotSeat')"; sleep 2
py "d.teleport('client', 152, -1830, 90)"; sleep 0.5; py "d.look_at('client', (152,-1644,190), keep=True)"
toarrive $M 120; echo "ARRIVE $(mark)"
py "f7.track(200, 2.0, ('server',), 'B')"
waitlog $M "Phase Turnaround -> BackIn" 120
sleep 1; ds server; ds client
sleep 5; ds client; py "f7.depot('server','BK'); f7.depot('client','BK')"; capl f7_b_countdown
waitlog $M "AUTO takes the back-in\|AUTO attempt" 30
sleep 3; ds client; py "d.set_view('server', -30, -110)"; sleep 1; capl f7_b_auto_backin
py "f7.depot('client','BK2')"
waitlog $M "LATCHED" 150; echo "LATCHED $(mark)"
waitlog $M "Phase 7/9: Cargo Unload" 15
dlog $M | grep -av "F7T. B " | head -90
[ "${FINISH:-1}" = "0" ] && exit 0
sleep 1; py "d.teleport('server', 60, -1380, -90); d.teleport('client', -60, -1300, -90)"; sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
$B "server|PayoutStatus"; sleep 2
capl f7_b_results
py "import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/payout'); import rc; rc.state('results')"; sleep 0.5
since $M "Fee recorded\|LogPayout\|NET\|Rating\|DOCKING\|\[RC\]" | grep -av "Bridge\]\|F7T" | cut -c30-300 | tail -30
