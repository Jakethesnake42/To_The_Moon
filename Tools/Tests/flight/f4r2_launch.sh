#!/bin/bash
# F4 round 2: new cargo mission (field on seed <seed>), host aboard, client in the pilot seat (AUTO), launch, wait for Cruise.
# usage: [CAPBOARD=1] f4r2_launch.sh [seed|off] [Cargo|Passenger]   (CAPBOARD: capture the Boarding HUD as boarding_<run>)
cd $(dirname $0); source f4r2_lib.sh
SEED=${1:-42}; RUN=${2:-Cargo}
if [ "$SEED" = "off" ]; then FIELD="NavField off"; else FIELD="NavField on seed $SEED"; fi
M=$(mark); echo "MARK $M"
loadf2; loadf4   # sys.path, drivers and f4 (needed once per editor session; cheap to repeat)
$B "server|NavFieldGod off" "server|$FIELD" "server|ShipRepairAll"; sleep 0.5
$B "server|MissionStart $RUN"; sleep 1.5
if [ -n "$CAPBOARD" ]; then sleep 1.5; cap boarding_${RUN}; fi
py "d.teleport('server',45,-1478,-100); d.teleport('client',-60,-1380,-90)"; sleep 1
if [ "$RUN" = "Passenger" ]; then $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; fi
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
py "p.use('client','FD_PilotSeat')"; sleep 2
$B "server|LaunchNow"; waitlog $M "Cruise leg" 60
py "d.set_view('client', -4.0, -90.0); d.look_at('server', (35.0, -1545.0, 132.0))"
since $M "Cruise leg\|Field\] Planned\|takes the pilot\|ShipRepairAll" | cut -c30-220
