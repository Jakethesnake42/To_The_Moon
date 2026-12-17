#!/bin/bash
# F4 round 2: host as the seated pilot (for the 1920x1080 host window), passenger run, field on seed <seed>: at the PA,
# host ShipDamage Antenna Dented (the notice goes to the requester) and capture both windows; then field core captures.
cd $(dirname $0); source f4r2_lib.sh
SEED=${1:-42}; RUN=${2:-Passenger}
M=$(mark); echo "MARK $M"
$B "server|NavFieldGod off" "server|NavField on seed $SEED" "server|ShipRepairAll"; sleep 0.5
$B "server|MissionStart $RUN"; sleep 1.5
py "d.teleport('client',45,-1478,-100); d.teleport('server',-60,-1380,-90)"; sleep 1
if [ "$RUN" = "Passenger" ]; then $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; fi
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
py "p.use('server','FD_PilotSeat')"; sleep 2
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60
py "d.set_view('server', -4.0, -90.0); d.look_at('client', (44.0, -1546.5, 124.0))"
waitlog $M "\[PA\] GIBBY" 90; $B "server|ShipDamage Antenna Dented"; sleep 0.9; cap host_pa_notice
$B "server|ShipDamage Antenna Intact"; sleep 3
for k in 1 2 3 4 5 6; do cap host_core_$k; sleep 0.8; done
since $M "Cruise leg\|takes the pilot\|PA\]\|Antenna set\|HIT:\|Near miss" | cut -c30-220
