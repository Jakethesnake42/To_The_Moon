#!/bin/bash
# F7 run F (2P PIE, Lvl_CargoRun): damage and docking, and stepping away.
#  1. Before the arrival: ThrusterRight (starboard pod) Broken and EngineBay Holed. The client mans the station; in the
#     back-in, hands off for 10 s with the lever at HOLD: the offset drifts to starboard (operator's left, -X); the
#     stick coughs (IsDockRcsCoughing in the track).
#  2. The client steps away (Space) mid back-in: controller none, the ship holds (closing to 0); the 15 s countdown, then
#     AUTO takes over.
#  3. Antenna Broken + ThrusterLeft Broken during AUTO: DockStatus odds (the next attempt's).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); M0=$M; echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
py "f7.man('client')"; sleep 3
py "d.teleport('server', -58, -2440, -90); d.look_at('server', (-58, -3200, 150), keep=True)"
toarrive $M 120; echo "ARRIVE $(mark)"; py "f7.gate_at(${GATEM:-300})"
$B "server|ShipDamage ThrusterRight Holed"; sleep 0.3; $B "server|ShipDamage EngineBay Holed"; sleep 0.5
waitlog $M "GATEAT" 90 && capl f7_f_gate_cockpit
waitlog $M "Phase Turnaround -> BackIn" 120; K0=$(mark)
py "f7.track(14, 0.5, ('server','client'), 'F1')"; py "f7.cough(14)"
sleep 14.5
since $K0 "F7T. F1 server" | awk 'NR%4==1' | cut -c50-240
since $K0 "COUGH" | head -5 | cut -c50-200; echo "coughs: $(since $K0 'COUGH on' | wc -l)"
ds client
# 2: steps away
py "f7.fly('client', far=1.0, near=0.4)"; sleep 6; py "f7.unfly('client')"
# 3: odds (before AUTO's roll)
$B "server|ShipDamage Antenna Holed"; sleep 0.3; $B "server|ShipDamage ThrusterLeft Holed"; sleep 0.5; ds server
S=$(mark); py "f7.step_away('client')"; py "f7.track(20, 1.0, ('server',), 'F2')"
sleep 3; ds client; capl f7_f_hold
waitlog $S "AUTO takes the back-in\|AUTO attempt" 25; echo "AUTO at $(mark)"
since $S "F7T. F2 server" | cut -c50-240
since $S "Docking:\|\[Dock\]" | grep -av "F7T" | cut -c40-260 | head -12
ds server
waitlog $M "LATCHED\|WAVE-OFF" 120; sleep 6
dlog $M0 | grep -av "F7T. F" | tail -60
