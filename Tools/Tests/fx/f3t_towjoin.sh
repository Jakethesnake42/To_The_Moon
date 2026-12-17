#!/bin/bash
# (1) Tow message to every player: hole all eight with net.RPC.Debug 1 (count ClientMessage RPCs), ShipDamageStatus on both.
# (2) Late join: damage + fire + junk, then client|reconnect: same state and visuals on the new client, no hit burst
#     replayed, no tow replay.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx/f3t_lib.sh
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 1.5
py "f3t.bursts_on()"; sleep 0.3
$B "server|net.RPC.Debug 1"; sleep 0.3
for z in Nose CabinPort CabinStarboard CargoHold EngineBay ThrusterLeft ThrusterRight Antenna; do $B "server|ShipDamage $z Holed"; sleep 0.3; done
sleep 1; $B "server|net.RPC.Debug 0"; sleep 0.3; stat tow
echo "TOW_RPCS $(tail -n +$M $LOG | grep -a 'ClientMessage' | grep -a -c 'Sent RPC')"
$B "server|ShipRepairAll"; sleep 1
$B "server|ShipHit CabinPort heavy"; sleep 0.5; $B "server|ShipDamage EngineBay Holed" "server|ShipDamage EngineBay Fire" "server|ShipDamage Nose Dented" "server|ShipDamage Nose Junk tray" "server|ShipDamage Nose Junk foil" "server|ShipDamage CargoHold Patched"; sleep 1.5
snap before_join; py "f3t.bursts('before_join')"
J=$(mark)
$B "client|reconnect"; sleep 8
snap after_join; py "f3t.bursts('after_join')"; sleep 0.5
echo "JOIN_MARK $J"
