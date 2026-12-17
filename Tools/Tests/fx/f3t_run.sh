#!/bin/bash
# F3 cargo run to Payout with damage. Usage: f3t_run.sh bill|tow|clean [tag]
#  bill : at "Arrival distance reached": Nose Dented, CabinPort Holed + Fire. After the clamps: ShipRepairAll and
#         ShipDamage Nose Holed (must not change the bill). Expected lines 100 + 450 + 300.
#  tow  : in Cruise, hole all eight zones (hull 0 -> TOWED); expected one 4,500 line, TOWED stamp, no EXEMPLARY.
#  clean: no damage (regression: no Ship repairs group).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx/f3t_lib.sh
MODE=${1:-clean}; T=${2:-$MODE}
M=$(mark); echo "MARK $M"
py "d.key('server','SpaceBar',hold=0.2)"; sleep 0.8
$B "server|MissionStart Cargo"; sleep 1.5
py "f3t.bursts_on()"; sleep 0.3
stat "$T.start"
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "@py|$P; d.stop(); d.teleport('server',-20,-850,0); d.teleport('client',-20,-1050,0)"; sleep 1
$B "server|LaunchNow"
waitlog $M "Cruise leg" 60 || exit 1
if [ "$MODE" = tow ]; then
  sleep 3
  for z in Nose CabinPort CabinStarboard CargoHold EngineBay ThrusterLeft ThrusterRight Antenna; do $B "server|ShipDamage $z Holed"; sleep 0.3; done
  sleep 1; stat "$T.holed"
fi
waitlog $M "Arrival distance reached" 200 || exit 1
if [ "$MODE" = bill ]; then
  $B "server|ShipDamage Nose Dented" "server|ShipDamage CabinPort Holed" "server|ShipDamage CabinPort Fire"; sleep 1
  stat "$T.arrival"
fi
waitlog $M "Repair bill frozen" 60
sleep 1.5; stat "$T.frozen"; $B "server|ShipDamageStatus" "client|ShipDamageStatus"; sleep 0.5
if [ "$MODE" = bill ]; then
  $B "server|ShipRepairAll"; sleep 0.8; $B "server|ShipDamage Nose Holed"; sleep 0.8; stat "$T.afterfreeze"
  $B "server|ShipDamageStatus" "client|ShipDamageStatus"; sleep 0.5
fi
waitlog $M "Phase.*Unload" 60
sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|NozzleToPort"; sleep 2; $B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
$B "server|PayoutStatus" "client|PayoutStatus"; sleep 1.5
py "f3t.bursts('$T')"; sleep 0.3
echo "MARK_END $(mark)"
