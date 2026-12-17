#!/bin/bash
# F3 replication cases under lag (default 100 ms / 2 %): state cycle on two zones (one from the client), a ShipHit spam on
# all zones (states must agree 2 s later, one burst per hit on each machine), a double hit on one zone in the same
# batch, then a tow + late join. Usage: f3t_lag.sh [lag] [loss]
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx/f3t_lib.sh
LAG=${1:-100}; LOSS=${2:-2}
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 1.5
$S/net_lag.sh $LAG $LOSS; sleep 1
$S/fx/f3t_A_states.sh EngineBay CabinPort >/dev/null
py "f3t.bursts_on()"; sleep 0.3
for z in Nose CabinPort CabinStarboard CargoHold EngineBay ThrusterLeft ThrusterRight Antenna; do $B "server|ShipHit $z"; sleep 0.05; done
$B "server|ShipHit Nose" "server|ShipHit Nose heavy"; sleep 0.05
$B "client|ShipHit Antenna" "client|ShipHit CargoHold"
sleep 2.5; stat spam; py "f3t.bursts('spam')"; sleep 0.5
for z in Nose CabinPort CabinStarboard CargoHold EngineBay ThrusterLeft ThrusterRight Antenna; do $B "server|ShipDamage $z Holed"; sleep 0.05; done
sleep 2.5; stat towlag
J=$(mark); $B "client|reconnect"; sleep 10
stat after_join_lag; snap after_join_lag; py "f3t.bursts('after_join_lag')"; sleep 0.5
echo "JOIN_MARK $J"
