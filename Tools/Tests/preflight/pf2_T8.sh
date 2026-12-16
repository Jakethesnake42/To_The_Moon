#!/bin/bash
# Stage 3d T8: door shut but not latched. pf2_T8.sh pop|latch|doorpop
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; P="import pf_driver as p, cargo_driver as d"; V=$1
$S/preflight/pf_setup.sh; $S/preflight/pf2_ready.sh nolatch nostrap1
$B "@py|$P; p.place('C-01',0,-750,90); d.teleport('client',100,-700,90); d.set_view('client',0,90)"; sleep 1
$B "server|LaunchNow"; sleep 13.5
case $V in
pop)   $B "@py|$P; p.track(12,0.25,tag='T8 pop')"; sleep 6; $S/cap_pie.sh pf2_T8_door_popped >/dev/null; sleep 7 ;;
latch) $B "@py|$P; p.go('server','PF_DoorLatch')"; sleep 0.8; $B "@py|$P; p.use('server','PF_DoorLatch',1.9)"; sleep 12 ;;
doorpop) $B "@py|$P; p.track(4,0.25,tag='T8 DoorPop')" "server|DoorPop"; sleep 5 ;;
esac
$B "server|LaunchStatus" "server|MissionStatus" "server|ManifestStatus"; sleep 0.5
