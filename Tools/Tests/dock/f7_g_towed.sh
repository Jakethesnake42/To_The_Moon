#!/bin/bash
# F7 run G (2P PIE, Lvl_CargoRun): TOWED gives the tug. In Cruise the hull is wrecked to 0 (ShipDamage on every zone)
# -> TOWED. At the arrival: the tug flies the approach; at the back-in TUG HAS CONTROL; the client mans the station
# (it must not get control); DockAuto miss is ignored or the tug docks anyway; the tug latches; no refusal; tow fee.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); M0=$M; echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
for Z in EngineBay CargoHold CabinPort CabinStarboard Nose Antenna ThrusterLeft ThrusterRight; do $B "server|ShipDamage $Z ${WORST:-Holed}"; sleep 0.3; done
sleep 1; $B "server|ShipDamageStatus server"; sleep 0.5
since $M "TOWED\|Hull at 0\|hull" | grep -av "Bridge\]" | cut -c30-260 | tail -4
py "f7.man('client')"; sleep 2
py "d.teleport('server', -58, -2440, -90); d.look_at('server', (-58, -3200, 150), keep=True)"
toarrive $M 150; echo "ARRIVE $(mark)"; py "f7.gate_at(300)"
waitlog $M "GATEAT" 90 && { py "f7.look_gate('server')"; sleep 0.4; capl f7_g_gate_look; py "f7.look_gate('server')"; }
$B "server|DockAuto miss"; sleep 0.5
py "f7.track(200, 2.0, ('server',), 'G')"
waitlog $M "Phase Turnaround -> BackIn" 120; sleep 3; ds client; capl f7_g_tug
py "f7.fly('client', far=1.0, near=0.4)"; sleep 6; py "f7.unfly('client')"; ds client
waitlog $M "LATCHED\|BERTH CLOSED" 150; echo "END $(mark)"; sleep 5
dlog $M0 | grep -av "F7T. G \|fly:" | tail -50
