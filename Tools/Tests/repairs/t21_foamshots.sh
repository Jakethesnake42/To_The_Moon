#!/bin/bash
# F5 test 21 (art): CabinStarboard fire grows (1 s vs 15 s), then the client foams it while the host watches from the side.
cd $(dirname $0); source f5_lib.sh
$B "server|MissionStart Cargo"; sleep 2
py "fp=f5.fire_point('CabinStarboard'); d.teleport('client', fp.x - 200, fp.y, 0); d.teleport('server', -60, -1330, 45)"; sleep 1.2
$B "client|RepairGive Extinguisher"; sleep 0.8
py "d.look_at('server', (60.0, -1100.0, 90.0)); f5.aim('client', f5.fire_point('CabinStarboard'))"; sleep 0.3
M=$(mark); $B "server|ShipDamage CabinStarboard Fire"; sleep 1.0; cap5 fire_size_1s >/dev/null; grey5 fire_size_1s_server.png
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs; sleep 14; cap5 fire_size_15s >/dev/null; grey5 fire_size_15s_server.png
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs
py "f5.aim('client', f5.fire_point('CabinStarboard'))"; sleep 0.3
py "f5.hold_e('client', 4.5)"; sleep 1.2; cap5 foamjet_side >/dev/null; grey5 foamjet_side_server.png; grey5 foamjet_side_client1.png
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs; sleep 1.0; cap5 foamjet_side2 >/dev/null
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/repairs; sleep 3; cap5 fire_out_steam2 >/dev/null
tail -n +$M $LOG | grep -a "Fire\]\|fire out\|put out\|Foam\|spread" | grep -v Bridge | cut -c30-200 | head
