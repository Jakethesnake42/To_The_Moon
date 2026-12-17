#!/bin/bash
# F5 test 19: art shots on Lvl_CargoRun (client view, colour + _Gray): each tool in hand, extinguisher gauge after a
# spray, tape roll after one use, and the Hull board with a taped ("held") Nose and an open CabinPort leak.
cd $(dirname $0); source f5_lib.sh
$B "server|MissionStart Cargo"; sleep 2
py "d.teleport('server', 100, -300, -90); d.teleport('client', 40, -930, 0)"; sleep 1.2
for t in Plate Welder Tape Wrench Extinguisher; do
  $B "client|RepairGive $t"; sleep 1.0; py "d.set_view('client', -12.0, 20.0)"; sleep 0.6
  cap5 hand_$t >/dev/null; grey5 hand_${t}_client1.png
  cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs
done
py "d.set_view('client', 10.0, 200.0)"; sleep 0.3; py "f5.hold_e('client', 2.0)"; sleep 2.6
py "d.set_view('client', -12.0, 20.0)"; sleep 0.6; cap5 hand_Extinguisher_after2s >/dev/null; grey5 hand_Extinguisher_after2s_client1.png
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs
# Hull board: Nose taped (held lens), CabinPort open (leak blinking); both players well clear of the holes
py "d.teleport('client', 0, -1250, -90); d.teleport('server', 100, -300, -90)"; sleep 1
$B "server|ShipDamage Nose Holed"; sleep 0.2; $B "server|RepairJob Nose tape"; sleep 0.5
py "d.teleport('client', 150, -250, -90)"; sleep 0.6
$B "server|ShipDamage CabinPort Holed"; sleep 1.0; $B "server|ShipDamage EngineBay Dented"; sleep 0.3
py "d.teleport('client', 0, -1380, -90)"; sleep 0.4; py "d.look_at('client', (0.0, -1594.0, 259.0))"; sleep 0.3
cap5 hullboard_a >/dev/null; sleep 0.45; cap5 hullboard_b >/dev/null; grey5 hullboard_a_client1.png
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs
$B "server|ShipDamage CabinPort Intact" "server|ShipDamage Nose Intact" "server|ShipDamage EngineBay Intact"
