#!/bin/bash
# Dome terminal T1 edge check (any test level, 2P PIE running, lag set): jump straight to the depot (MissionJump), then
# both crew slide along the dome wall and the tube rails toward the void the way a player cutting a corner would; every
# walk must end on the floor (Z 133), never off it. RUN=Passenger|Cargo (default Passenger: jumps to ShoreLeave).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dome/t1_lib.sh
loadt1
M=$(mark); RUN=${RUN:-Passenger}
$B "server|NavField off"; sleep 0.3; $B "server|MissionStart $RUN"; sleep 2
[ "$RUN" = "Passenger" ] && $B "server|MissionJump ShoreLeave" || $B "server|MissionJump CargoUnload"
waitlog $M "\[Client\] Exterior: Depot" 30 >/dev/null; sleep 2
t "d.teleport('server', 60, -1000, 90); d.teleport('client', -60, -1000, 90)" 1
t "d.teleport('server', 60, 2600, 90); d.teleport('client', -60, 2600, 90)" 1.5
W=$(mark)
wk server 1450 3200 8; wk client -1450 3200 8
wk server 0 600 25; wk client 0 600 25
wk server 0 1200 8; wk client 0 1250 8
wk server 700 1500 6; wk client -700 1500 6
wk server 0 600 12; wk client 0 600 12
t "d.teleport('server', 0, 2600, 90); d.teleport('client', 0, 2400, 90)" 1.5
wk server 1200 1600 10; wk client -1200 1600 10
wk server 0 600 25; wk client 0 600 25
t "d.teleport('server', 0, 3200, 90); d.teleport('client', 0, 3000, 90)" 1.5
wk server 0 5000 10; wk client 1500 5000 10
t "e=d.server_pawn('server').get_actor_location(); c=d.server_pawn('client').get_actor_location(); t.log('EDGEEND server (%.0f, %.0f, %.0f) client (%.0f, %.0f, %.0f)' % (e.x, e.y, e.z, c.x, c.y, c.z))" 0.5
echo "== walks (Z must be 133)"; since $W "walk \(ARRIVED\|TIMEOUT\)" | cut -c60-250
since $W "EDGEEND" | cut -c60-250
echo "DONE $(mark)"
