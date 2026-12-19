#!/bin/bash
# Stage 14a test 4 (Docs/MixedRuns_Plan.md, "14a code, as built", test 4): a full mixed run in Lvl_PassengerRun, 2P.
# MissionStart Mixed; passengers aboard and seated; the three crates set next to tie-downs L1/L2/L3 and strapped by
# real Use (host); bags L-01..L-03 set in the LUGGAGE rack, L-04 (trunk) left loose on the hold floor; PreflightAllDone
# for the other items; every check signed but CARGO STRAPS (so a loose bag would show as "Load shifted" if it counted);
# launch, AUTO cruise, DockAuto clean, unload the crates (not the bags), sign, shore leave (horn, passengers back),
# refuel, depart; the statement on both machines. Shots to Saved/Shots/Mixed14 (m14_t4_*).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh
M=$(mark); echo "MARK $M"
q() { $B "@py|import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe); $1" >/dev/null; sleep ${2:-0.6}; }
$B "server|EventBlowoutRoll off" "server|NavField off" "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
$B "server|MissionStart Mixed"; sleep 2
cap14 m14_t4_dock_boarding
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
q "m14probe.place('C-01', -80, -725, 40)"; q "m14probe.place('C-03', -80, -1035, 40)"; q "m14probe.place('C-04', -80, -1335, 40)"
q "m14probe.place('L-01', 102, -840, 45)"; q "m14probe.place('L-02', 102, -900, 45)"; q "m14probe.place('L-03', 102, -960, 45)"
q "m14probe.place('L-04', 0, -800, 50, 90)" 2.5
# the host straps each crate at its tie-down (real Use, held)
strap() { q "d._lookers.clear(); d.teleport('server', $1, $2, $3); d.look_at('server', ($4, $5, 20), True)" 1.0; py "d.key('server','E',2.2)"; sleep 3; }
strap 40 -650 180 -80 -650
strap 40 -950 180 -80 -950
strap 40 -1250 180 -80 -1250
q "d._lookers.clear()"
$B "server|ManifestStatus" "server|ChecklistStatus"; sleep 1.5
q "m14probe.state('T4 boarded')" 1.5
q "m14probe.state('T4 strapped', ['C-'])" 1.5
q "d.teleport('server', 0, -560, -90); d.teleport('client', 0, -500, -90)" 1.5
cap14 m14_t4_hold_loaded
$B "server|ReadyToLaunch"; sleep 2
$B "server|PreflightAllDone"; sleep 1.5
for i in Door Cart Gyro Hose Belts; do $B "server|CheckSign $i"; sleep 0.6; done
$B "server|ChecklistStatus" "client|ChecklistStatus"; sleep 1.5
q "d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -2000, -90)" 1.5
cap14 m14_t4_checklist
$B "server|LaunchNow"
waitlog $M "Phase 5/11: Cruise" 150 >/dev/null; echo "CRUISE $(mark)"
$B "server|PaxBelt All" "server|NavFuel 100"; sleep 1
q "m14probe.state('T4 cruise')" 1.5
waitlog $M "Phase 7/11: Arrival" 200 >/dev/null; echo "ARRIVAL $(mark)"
for i in $(seq 1 60); do tail -n +$M $LOG | grep -aq "Turnaround -> BackIn\|BackIn" && break; sleep 2; done
$B "server|DockAuto clean"; sleep 1
waitlog $M "Phase 8/11: Cargo Unload" 150 >/dev/null; echo "UNLOAD $(mark)"
sleep 1; q "d.teleport('server', 60, -1380, -90); d.teleport('client', -60, -1300, -90)" 1
$B "server|CargoToZone C-01"; sleep 1; $B "server|CargoToZone C-03"; sleep 1; $B "server|CargoToZone C-04"; sleep 2
$B "server|SignDelivery"; sleep 3
waitlog $M "Phase 9/11: Shore Leave" 30 >/dev/null; echo "SHORE $(mark)"
# a real shore leave: wait for the passengers to be ashore (or free time), let them have 30 s, sound the horn, give them
# 90 s to walk back by themselves; only then teleport anyone still out (SHOREWAIT=0 keeps the old quick recall)
if [ "${SHOREWAIT:-1}" = "1" ]; then
  $B "server|SeatBeltSign off"; waitlog $M "Shore leave: free time starts" 90 >/dev/null; sleep 30
  $B "server|ShoreStatus"; sleep 1; cap14 m14_t4_shore_leave
  $B "server|ShoreHorn"; waitlog $M "Shore leave: all aboard" 90 >/dev/null || { echo "NOT ALL BACK"; $B "server|PaxToShip All"; sleep 3; }
else
  sleep 8; $B "server|ShoreHorn"; sleep 15; $B "server|PaxToShip All"; sleep 3; $B "server|PaxSeat All"; sleep 3; $B "server|PaxBelt All"; sleep 2
fi
$B "server|ShoreStatus"; sleep 1
waitlog $M "Phase 10/11: Refuel" 120 >/dev/null; echo "REFUEL $(mark)"
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 5
waitlog $M "Phase 11/11: Payout" 60 >/dev/null; echo "PAYOUT $(mark)"
sleep 3; $B "server|PayoutStatus"; sleep 2
cap14 m14_t4_statement_summary
echo "DONE $(mark)"
