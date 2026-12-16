#!/bin/bash
# Stage 4 U5: dents at the home dock (Boarding). Throw the Fragile at the floor (dent), drop the Standard from carry
# height (no dent), throw the Small onto the floor (no dent), shove C-04 against the hold wall 5 s (no dent),
# then CargoToHold All / CargoToZone All (after a jump) / MissionStart: no new dents.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; A=$S/arrival
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
P="import pf_driver as p, cargo_driver as d, ar"
grab() { $B "@py|$P; ar.approach('$1','$2',$3)"; sleep 0.5; $B "@py|$P; d.look_at('$1','$2',keep=True)"; sleep 0.5; $B "@py|$P; d.key('$1','LeftMouseButton')"; sleep 0.8; $B "@py|$P; d._lookers.pop('$1',None)"; }
M=$(wc -l < $LOG)
$B "server|MissionStart Cargo"; sleep 2
# 1. host throws C-03 (Fragile) at the floor
grab server C-03 110
$B "@py|$P; d.set_view('server',-35,-90)"; sleep 0.5
$B "@py|$P; ar.sample(('C-03',),2.5,'C-03 thrown at floor'); d.key('server','RightMouseButton')"; sleep 3
# 2. client drops C-02 (Standard) from carry height (view level)
grab client C-02 120
$B "@py|$P; d.set_view('client',0,-90)"; sleep 0.6
$B "@py|$P; ar.sample(('C-02',),2.5,'C-02 dropped from carry height'); d.key('client','LeftMouseButton')"; sleep 3
# 3. host throws C-01 (Small) onto the floor
grab server C-01 110
$B "@py|$P; d.set_view('server',-25,-90)"; sleep 0.5
$B "@py|$P; ar.sample(('C-01',),2.5,'C-01 thrown onto floor'); d.key('server','RightMouseButton')"; sleep 3
$B "server|CrateStatus" "client|CrateStatus"; sleep 0.5
$B "@py|$P; ar.cond('after throws')"; sleep 0.3
$B "@py|$P; d.teleport('server',150,-250,-90); d.set_view('server',-30,-100); d.teleport('client',-100,-250,-60); d.set_view('client',-30,-70)"; sleep 1.2
$A/ar_cap.sh ar1_U5_fragile_dented_both >/dev/null
# 4. shove C-04 (Heavy) against the hold's right wall for 5 s
$B "@py|import pf_driver as p; p.place('C-04',115,-900,0)"; sleep 1.5
$B "@py|$P; d.teleport('client',-60,-900,0); d.set_view('client',0,0)"; sleep 0.8
M4=$(wc -l < $LOG)
$B "@py|$P; d.walk('client',400,-900,timeout=5.0)"; sleep 5.5
$B "server|CrateStatus"; sleep 0.5
# 5. teleports: CargoToHold All, jump + CargoToZone All, MissionStart
$B "server|CargoToHold All"; sleep 2
$B "server|MissionJump CargoUnload"; sleep 2
$B "server|CargoToZone All"; sleep 3
$B "server|CrateStatus"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2
$B "server|CrateStatus" "client|CrateStatus"; sleep 0.5
$B "@py|$P; ar.cond('after MissionStart')"; sleep 0.3
echo "U5 from $M (shove $M4)"
