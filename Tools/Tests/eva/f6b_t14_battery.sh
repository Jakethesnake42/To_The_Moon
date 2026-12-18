#!/bin/bash
# F6b test 14 (one AUTO Cruise): the rivet gun battery holds 16 rivets (the rack's 4 plates). 16 real rivets plus the 17th
# don't fit one Cruise (and MissionStart refills the battery), so: max_charge is read (16), the charge is preset to PRESET
# (default 8, the state after 2 plates), then the client seats a plate per zone with the debug "EvaJob <Zone> seat" (it lets
# go: the clamps bite after 2 s) and the host rivets 4 times: "battery 7" .. "battery 0". Then the "17th": a third plate on
# CargoHold and one more E: expect "[Ship] The rivet gun's battery is flat. (BATTERY NOT INCLUDED.)".
# The host is handed the gun after each teleport (a teleport with a lanyard tool in hand snags it back onto the belt).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.0
$B "server|ShipDamage CabinPort Patched" "server|ShipDamage CabinStarboard Patched" "server|ShipDamage CargoHold Patched"; sleep 0.6
seat() { py "f6b.stand('client','$1',100,0,-30); f6b.stand('server','$1',100,0,40)"; sleep 0.6
  $B "client|RepairGive HullPlate"; sleep 0.7; py "f6b.look('client','$1')"; sleep 0.2; $B "client|EvaJob $1 seat"
  $B "server|RepairGive RivetGun"; sleep 2.0; }
$B "server|RepairGive RivetGun"; sleep 0.6; py "f6b.log('GUN full ' + f6b.gun_line())"
py "f6b.tools('RivetGun','server')[0].set_editor_property('charge', ${PRESET:-8}.0)"; sleep 0.4; py "f6b.log('GUN preset ' + f6b.gun_line())"
for Z in ${ZONES:-CabinPort CabinStarboard}; do
  echo "Z_$Z $(mark)"; seat $Z
  for i in 1 2 3 4; do py "f6b.look('server','$Z'); d.key('server','E',1.7)"; sleep 1.95; done
  py "f6b.log('GUN after $Z ' + f6b.gun_line())"
done
echo "R17 $(mark)"; seat CargoHold; py "f6b.look('server','CargoHold'); d.key('server','E',1.7)"; sleep 0.8; capl f6b_battery_flat; sleep 1.2
$B "server|ShipDamageStatus server"; sleep 0.6
since $M "GUN\|battery\|FIXED\|no free\|refused" | grep -v "Bridge\]\|CYCLE now\|Wheel now" | cut -c30-230
