#!/bin/bash
# Stage 3d: do the pre-flight jobs by hand (host), skipping the ones named. pf2_ready.sh [nodoor|nolatch|nostrap1|nostrap2|nostrap3|nocart|nogyro|nohose]...
# Run after pf_setup.sh. Door starts open, gyro off, hose plugged, cart loose at the door.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; P="import pf_driver as p, cargo_driver as d"
has() { [[ " $* " == *" $SK "* ]]; }
ARGS=" $* "
skip() { [[ "$ARGS" == *" $1 "* ]]; }
if ! skip nodoor; then
  $B "@py|$P; p.go('server','PF_DoorButton_Inside')"; sleep 0.8
  $B "@py|$P; p.use('server','PF_DoorButton_Inside',0.2)"; sleep 2.5
  if ! skip nolatch; then $B "@py|$P; p.go('server','PF_DoorLatch')"; sleep 0.8
    $B "@py|$P; p.use('server','PF_DoorLatch',1.9)"; sleep 2.5; fi
fi
# cart first: it starts at (0,-560), where the L1 strapper stands
$B "@py|$P; d.stop('server'); p.place('CART',140,-1400,90,z=37)"; sleep 1   # in its bay either way; nocart leaves it unclamped
if ! skip nocart; then
  $B "@py|$P; p.go('server','PF_CartBay')"; sleep 0.8
  $B "@py|$P; p.use('server','PF_CartBay',1.4)"; sleep 2
fi
skip nostrap1 || { $B "@py|$P; d.stop('server'); d.teleport('server',15,-610)"; sleep 0.8; $B "@py|$P; p.use('server','PF_TieDown_L1',1.9)"; sleep 2.5; }
skip nostrap2 || { $B "@py|$P; d.stop('server'); d.teleport('server',-15,-990)"; sleep 0.8; $B "@py|$P; p.use('server','PF_TieDown_R2',1.9)"; sleep 2.5; }
skip nostrap3 || { $B "@py|$P; d.stop('server'); d.teleport('server',15,-1210)"; sleep 0.8; $B "@py|$P; p.use('server','PF_TieDown_L3',1.9)"; sleep 2.5; }
skip nogyro || { $B "@py|$P; d.stop('server'); p.go('server','PF_GyroToggle')"; sleep 0.8; $B "@py|$P; p.use('server','PF_GyroToggle',0.2)"; sleep 1.2; }
skip nohose || { $B "@py|$P; d.stop('server'); p.go('server','PF_FuelPort')"; sleep 0.8; $B "@py|$P; p.use('server','PF_FuelPort',1.4)"; sleep 2.5; }
$B "@py|$P; d.stop('server'); d.teleport('server',0,-800,-90)"; sleep 0.5
$B "server|ChecklistStatus"; sleep 0.5
