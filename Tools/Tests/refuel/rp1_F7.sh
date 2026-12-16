#!/bin/bash
# Stage 5 F7 solo (1-player listen server PIE): host takes the nozzle, plugs in, flips the pump clip (20 L/s hands-free),
# braces the surges himself, fills inside the solo pump slot (120 s x1.25 = 150 s), hangs the nozzle up, departs.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel/rp_lib.sh
$R/rp_setup.sh
mark F7_start
take_nozzle server 1.5
plug_in server
$B "@py|import rp; rp.state('F7 plugged')"; sleep 0.3
$B "@py|import pf_driver as p; p.go('server','RP_PumpClip')"; sleep 1.2
$B "@py|import pf_driver as p; p.use('server','RP_PumpClip',0.2)"; sleep 1.5
$B "@py|import rp; rp.state('F7 clipped')"; sleep 0.3
$B "@py|import cargo_driver as d; d.teleport('server',120,-200,-90)"; sleep 1
$B "@py|import rp; rp.auto_brace('server', 2.0, aim_at=(120,-400,185))"
M=$(wc -l < $LOG)
$S/refuel/rp_cap.sh rp1_F7_solo_clip >/dev/null
waitlog $M "Tank FULL" 120
$B "@py|import rp; rp.auto_brace(None); rp.state('F7 full')"; sleep 0.5
$B "server|RefuelStatus"; sleep 0.5
pull_out server
holster server
depart server 1.4 server; sleep 4
$B "server|PayoutStatus"; sleep 1
mark F7_END
