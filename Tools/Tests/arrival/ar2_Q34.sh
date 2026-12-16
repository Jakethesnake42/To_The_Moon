#!/bin/bash
# Stage 4 retest Q3 + Q4 at the home dock (Boarding). Needs a crunch sound on the Fragile/Standard types in memory
# (ar2 used /Engine/VREditor/Sounds/VR_shep_scale_down_04, never saved) so au.Debug.ListWaves shows each crunch per machine.
# Q3: host throws the Fragile at the floor (dent), client drops the Standard from carry height and sets it down again,
#     host throws the Small onto the floor (no dents).
# Q4: client late-joins with C-03 dented (no crunch on join), then a fresh dent on C-03 crunches on both machines.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; A=$S/arrival
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
P="import pf_driver as p, cargo_driver as d, ar"
mark() { $B "@py|import ar; ar.log('== $1')"; sleep 0.3; }
waves() { $B "server|au.Debug.ListWaves" "client|au.Debug.ListWaves"; sleep 0.4; }
grab() { $B "@py|$P; ar.approach('$1','$2',$3)"; sleep 1.0; $B "@py|$P; d.look_at('$1','$2',keep=True)"; sleep 0.5; $B "@py|$P; d.key('$1','LeftMouseButton')"; sleep 0.8; $B "@py|$P; d._lookers.pop('$1',None)"; }
$B "server|MissionStart Cargo"; sleep 2
$B "server|CrateStatus"; sleep 0.5
mark Q3_fragile_throw
grab server C-03 110
$B "@py|$P; d.set_view('server',-35,-90)"; sleep 0.5
$B "@py|$P; ar.sample(('C-03',),2.5,'C-03 thrown at floor'); d.key('server','RightMouseButton')"; sleep 0.9
waves; sleep 2
mark Q3_standard_drop
grab client C-02 120
$B "@py|$P; d.set_view('client',0,-90)"; sleep 0.6
$B "@py|$P; ar.sample(('C-02',),2.5,'C-02 dropped from carry height'); d.key('client','LeftMouseButton')"; sleep 0.9
waves; sleep 2
mark Q3_standard_setdown
grab client C-02 120
$B "@py|$P; ar.set_down('client')"; sleep 0.6
$B "@py|$P; ar.sample(('C-02',),2.5,'C-02 set down'); d.key('client','LeftMouseButton')"; sleep 0.9
waves; sleep 2
mark Q3_small_throw
grab server C-01 110
$B "@py|$P; d.set_view('server',-25,-90)"; sleep 0.5
$B "@py|$P; ar.sample(('C-01',),2.5,'C-01 thrown onto floor'); d.key('server','RightMouseButton')"; sleep 0.9
waves; sleep 2
$B "server|CrateStatus" "client|CrateStatus"; sleep 0.5
$B "@py|$P; ar.cond('after Q3')"; sleep 0.3
$B "@py|$P; d.teleport('server',150,-250,-90); d.set_view('server',-30,-100); d.teleport('client',-100,-250,-60); d.set_view('client',-30,-70)"; sleep 1.2
$A/ar_cap.sh ar2_Q3_after_throws >/dev/null
mark Q4_latejoin
$B "client|reconnect"
for i in 1 2 3 4 5 6 7 8; do sleep 1; $B "client|au.Debug.ListWaves"; done
sleep 1
$B "client|CrateStatus"; sleep 0.5
$B "@py|$P; d.install(); ar.cond('after late join')"; sleep 0.5
mark Q4_fresh_dent
$B "server|CrateDamage C-03"; sleep 0.3
waves; sleep 0.5
$B "server|CrateStatus" "client|CrateStatus"; sleep 0.5
$B "@py|$P; d.teleport('server',150,-250,-90); d.set_view('server',-30,-100); d.teleport('client',-100,-250,-60); d.set_view('client',-30,-70)"; sleep 1.5
$A/ar_cap.sh ar2_Q4_after_latejoin_fresh_dent >/dev/null
mark Q34_END
