#!/bin/bash
# Stage 17 V2 round 2 PIE checks (after 4e1a2df/49538f1). Source it after v2go in 3P PIE (pie 3) on Lvl_PassengerRun,
# then call the step functions; each logs its own lines and takes shots into $SH2 with the TAG suffix (TAG=l0 / l100).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/v2_lib.sh
source $SH2/names.sh
TAG=${TAG:-l0}
$B "server|p.NetShowCorrections 1" "client|p.NetShowCorrections 1" >/dev/null
C2=$(grep -a "BLACKED OUT\|ThePower" $LOG | grep -ao "ThePower-[0-9A-F]*" | grep -v "$H\|$C" | tail -1)
fresh() {  # everyone revived and topped up, hatch open (vented hold)
  local n; for n in $C $C2; do $B "server|Revive $n"; done; sleep 2.5; $B "server|EvaCycle open force"
  for n in $H $C $C2; do $B "server|VitalsSet Air 100 $n" "server|VitalsSet Warmth 100 $n"; done; sleep 0.5; }
vit() { local m=$(mark); $B "server|Vitals ${1:-$C}"; sleep 0.5; tail -n +$m $LOG | grep -ao "Vitals: Air.*" | cut -c1-160 | head -1; }

# Canister: refusals (nobody, conscious), then the revive on a blacked-out client
canister() {
  local M=$(mark); echo "== canister $TAG (mark $M)"
  fresh; py "d.teleport('client',30,-660,90); d.teleport('server',150,-560,0); d.teleport('client2',-80,-520,-60)"; sleep 2
  # take a canister from the rack (LMB grab), retry
  local i; for i in 1 2 3 4 5 6; do py "d.look_at('server',(186,${CANY:--525},66))"; sleep 0.2; rend Server; py "d.key('server','LeftMouseButton',0.2)"; sleep 1; tail -n +$M $LOG | grep -aq "grabbed AirCanister" && break; done
  tail -n +$M $LOG | grep -a "grabbed AirCanister" | tail -1 | cut -c40-160
  py "d.teleport('server',60,-560,250)"; sleep 0.8
  # aimed at nobody (the ceiling)
  py "d.set_view('server',60,90)"; sleep 0.2; rend Server; local m=$(mark); py "d.key('server','E',0.3)"; sleep 1
  tail -n +$m $LOG | grep -a "Use begin" | grep -av Bridge | cut -c40-220 | tail -1; cap2 v2r2_can_nobody_$TAG >/dev/null
  # aimed at the conscious client
  v2py "v2.look_body('server', dz=40)"; sleep 0.2; rend Server; m=$(mark); py "d.key('server','E',0.3)"; sleep 1
  tail -n +$m $LOG | grep -a "Use begin" | grep -av Bridge | cut -c40-220 | tail -1
  # blacked out: give air
  $B "server|Blackout $C"; sleep 2.5; v2py "v2.sample('C2_canister_$TAG', 12)"
  for i in 1 2 3; do v2py "v2.look_body('server')"; sleep 0.2; rend Server; m=$(mark); py "d.key('server','E',2.6)"; sleep 3.2; tail -n +$m $LOG | grep -aq "woke up" && break; done
  sleep 0.8; cap2 v2r2_can_woke_$TAG >/dev/null; sleep 4
  tail -n +$M $LOG | grep -a "Use begin\|Use complete\|starts giving\|nobody to give\|woke up\|Waking\|woozy\|back to normal\|BLACKED\|DIED" | grep -av "Bridge\|Cmd:" | cut -c12-24,40-210
  v2py "v2.cans('$TAG')"; sleep 0.4; grep -a "\[V2\] CAN $TAG" $LOG | tail -2 | cut -c60-200
  v2py "v2.look_body('server', dz=40)"; py "d.set_view('server',-30,180)"; sleep 0.2; rend Server; cap2 v2r2_can_empty_$TAG >/dev/null
}

# Sprint blackout: the client runs, Blackout mid-run; sample the slide and the camera
sprint() {
  local M=$(mark); echo "== sprint $TAG (mark $M)"
  fresh; py "d.teleport('client',0,-1500,90); d.teleport('server',-150,-1200,90); d.teleport('client2',150,-900,180)"; sleep 2
  py "d.set_view('client',0,90)"; v2py "v2.sample('A2_sprint_$TAG', 7)"; py "d.key('client','LeftShift',3.0); d.key('client','W',3.0)"; sleep ${SPRINTT:-0.8}
  $B "server|Blackout $C"; sleep 1.2; cap2 v2r2_sprint_$TAG >/dev/null; sleep 4.5
  tail -n +$M $LOG | grep -a "BLACKED\|blackout stop\|Limp" | grep -av "Bridge\|Cmd:" | cut -c12-24,40-200 | head -4
}

# Carry with a 3rd viewer: lift blend, shoulder pose, the client camera
carry3() {
  local M=$(mark); echo "== carry3 $TAG (mark $M)"
  fresh; py "d.teleport('client',0,-1300,90); d.teleport('server',-20,-1390,70); d.teleport('client2',160,-1150,200)"; sleep 2
  $B "server|Blackout $C"; sleep 2.2; v2py "v2.sample('B2_carry_$TAG', 10)"; lift || return 1
  local i; for i in 0 1 2 3; do v2py "import cargo_driver as d; h=v2.P['Sh'].get_actor_location(); d.look_at('client2',(h.x,h.y,h.z+30))"; burst c2r2_${TAG}_$i 1 100 "Client 2" >/dev/null; sleep 0.3; done
  cap2 v2r2_carry_still_$TAG >/dev/null
  py "d.set_view('server',0,90)"; py "d.key('server','W',2.5)"
  for i in 4 5 6; do v2py "import cargo_driver as d; h=v2.P['Sh'].get_actor_location(); d.look_at('client2',(h.x,h.y,h.z+30))"; burst c2r2_${TAG}_$i 1 100 "Client 2" >/dev/null; sleep 0.4; done
  cap2 v2r2_carry_walk_$TAG >/dev/null; sleep 1
  mv /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals/burst/c2r2_${TAG}_* $SH2/burst/ 2>/dev/null
  # toss (hold RMB) and measure
  v2py "v2.gap('pretoss')"; py "d.set_view('server',0,90)"; sleep 0.3; py "d.key('server','RightMouseButton',0.7)"; sleep 2.5; v2py "v2.gap('toss')"; sleep 0.4
  tail -n +$M $LOG | grep -a "carried pose\|on the shoulder\|lifts\|off .*shoulder\|GAP" | grep -av "Bridge\|Cmd:" | cut -c12-24,40-200
}

# Next to the suitcases: blackout, wait 20 s, forced sleep and creep
suitcase() {
  local M=$(mark); echo "== suitcase $TAG (mark $M)"
  fresh; py "d.teleport('client',-89,-1162,90); d.teleport('server',0,-1300,90)"; sleep 2
  $B "server|Kill $C"; $B "server|EvaCycle close force"; sleep 3; v2py "v2.awake_name(tag='s3')"; sleep 17; v2py "v2.awake_name(tag='s20')"; sleep 0.4
  tail -n +$M $LOG | grep -a "forced to sleep\|\[V2\] AWAKE" | grep -av "Bridge\|py ok" | cut -c12-24,40-230
}

# Label reach: name from 3 m, "RMB: carry" only within 2 m; then the death record in a vented hold
labels() {
  local M=$(mark); echo "== labels $TAG (mark $M)"
  fresh; py "d.teleport('client',0,-1000,90)"; sleep 1.5; $B "server|Blackout $C"; sleep 2
  local dist; for dist in 280 230 170; do py "d.teleport('server',0,-1000-$dist,90)"; sleep 0.8; v2py "v2.look_body('server')"; sleep 0.2; rend Server; cap2 v2r2_label_${dist}_$TAG >/dev/null; done
  sleep 14; vit | head -1; local m=$(mark); $B "server|Vitals $C"; sleep 0.5; tail -n +$m $LOG | grep -ao "Deaths.*" | cut -c1-200 | head -1
}
