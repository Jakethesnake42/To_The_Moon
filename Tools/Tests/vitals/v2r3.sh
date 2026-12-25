#!/bin/bash
# Stage 17 V2 round 3 PIE checks (after 2cf333b/7df5670): 3P PIE (NP=3 v2go), client 2 carries the client, the host
# watches. Source after v2r2.sh. TAG sets the shot suffix.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/v2r2.sh
C2PY="[c for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.Character) if c.player_state and c.player_state.get_player_name()=='$C2'][0]"
# pyv "<expr>": evaluate a python expression in the editor (v2 loaded) and echo its value
pyv() { v2py "import cargo_driver as d; unreal.log('[V2] OUT ' + str($1))"; sleep 0.4; grep -a "\[V2\] OUT " $LOG | grep -v "py ok" | tail -1 | sed 's/.*\[V2\] OUT //'; }
corrs() { local a=$1 b=${2:-$(mark)}; sed -n "${a},${b}p" $LOG | grep -a "Client: Error for\|correction .*half height" | grep -av "is 0.000" | sed 's/.*\(..\...\....\):[0-9]*\].*\(Error for [^ ]*\).* is \([0-9.]*\).*/\1 \2 \3 cm/; s/.*\(..\...\....\):[0-9]*\].*\(correction .*\)/\1 \2/' | cut -c1-140; }

# Standing blackout, then the sprint blackout: corrections after each, the lowest camera and capsule
blackouts() {
  echo "== blackouts $TAG"; fresh; py "d.teleport('client',0,-1000,90); d.teleport('server',150,-800,180); d.teleport('client2',-150,-800,0)"; sleep 3
  local M=$(mark); $B "server|Blackout $C"; sleep 2.5; echo "-- standing blackout corrections:"; corrs $M
  SPRINTT=1.3; local M2=$(mark); sprint >/dev/null 2>&1; echo "-- sprint blackout corrections (from the blackout on):"
  local mb=$(tail -n +$M2 $LOG | grep -an "BLACKED OUT" | head -1 | cut -d: -f1); corrs $((M2 + mb - 3))
  python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/sprint_stats.py /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals2/data/A2_sprint_$TAG.csv
  python - <<PY
import csv
r=[{k:float(v) for k,v in x.items()} for x in csv.DictReader(open('C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals2/data/A2_sprint_$TAG.csv'))]
print('client capsule lowest z %.0f (limp 77, floor 35); frames with camera under the floor: %d' % (min(x['ccz'] for x in r), sum(1 for x in r if x['camz'] < 35)))
PY
}

# Client 2 lifts the client: rise on the carried client's screen, mouse look on the carried client, carrier/watcher views, toss
carry2() {
  echo "== carry2 $TAG"; fresh; py "d.teleport('client',0,-1300,90); d.teleport('client2',-20,-1390,70); d.teleport('server',160,-1150,200)"; sleep 2.5
  $B "server|Blackout $C"; sleep 2.2; v2py "v2.sample('B3_carry_$TAG', 12)"; local M=$(mark); lift client2 "Client 2" || return 1
  sleep 0.6; v2py "import cargo_driver as d; c2=$C2PY; unreal.log('[V2] BODYYAW before %.1f' % v2.P['Sc'].get_actor_rotation().yaw)" ; py "d.set_view('client',-10,0)"; sleep 0.8; v2py "unreal.log('[V2] BODYYAW after %.1f' % v2.P['Sc'].get_actor_rotation().yaw)"
  py "d.set_view('client',-10,180)"; sleep 0.6
  v2py "import cargo_driver as d; h=v2.P['Sc'].get_actor_location(); d.look_at('server',(h.x,h.y,h.z))"; sleep 0.3; cap2 v2r3_carry_views_$TAG >/dev/null
  py "d.set_view('client2',-45,90)"; sleep 0.3; rend "Client 2"; cap2 v2r3_carrier_down_$TAG >/dev/null
  py "d.set_view('client2',0,90)"; sleep 0.3; v2py "import cargo_driver as d; c2=$C2PY; b=v2.P['Sc'].get_actor_location(); unreal.log('[V2] PRETOSS carrier (%.0f,%.0f) body (%.0f,%.0f,%.0f)' % (c2.get_actor_location().x, c2.get_actor_location().y, b.x,b.y,b.z))"
  py "d.key('client2','RightMouseButton',0.7)"; sleep 3; v2py "import cargo_driver as d; c2=$C2PY; b=v2.P['Sc'].get_actor_location(); a=c2.get_actor_location(); unreal.log('[V2] TOSS body (%.0f,%.0f,%.0f) carrier-body %.0f cm' % (b.x,b.y,b.z, ((a.x-b.x)**2+(a.y-b.y)**2)**0.5))"; sleep 0.4
  tail -n +$M $LOG | grep -a "lifts\|carried pose\|off .*shoulder\|server's spot\|BODYYAW\|PRETOSS\|\[V2\] TOSS" | grep -av "Bridge\|py ok" | cut -c12-24,40-200
  echo "-- corrections during the carry and toss:"; corrs $M
}

# Lift reach: the host standing at edge-to-edge gaps from the lying body; shot of the prompt and a lift try at each
reach() {
  echo "== reach $TAG"; fresh; py "d.teleport('client',0,-1000,90)"; sleep 1.5; $B "server|Blackout $C"; sleep 2.5
  local R=$(pyv "'%.0f %.0f' % (v2.P['Sc'].capsule_component.get_scaled_capsule_radius(), v2.P['Sh'].capsule_component.get_scaled_capsule_radius())")
  echo "radii body/host: $R"; local rb=${R% *} rh=${R#* } gap
  for gap in ${GAPS:-120 150 180 260 300 330}; do
    local cy=$(python -c "print(-1000 - $gap - $rb - $rh)"); py "d.teleport('server',0,$cy,90)"; sleep 0.8
    v2py "v2.look_body('server')"; sleep 0.2; rend Server; cap2 v2r3_reach_${gap}_$TAG >/dev/null
    local m=$(mark) t; for t in 1 2 3; do v2py "v2.look_body('server')"; sleep 0.2; rend Server; py "d.key('server','RightMouseButton',0.3)"; sleep 0.8; tail -n +$m $LOG | grep -aq "lifts\|can't lift" && break; done
    echo "gap $gap: $(tail -n +$m $LOG | grep -a "lifts\|can't lift" | grep -av Bridge | cut -c60-160 | head -1)"
    if tail -n +$m $LOG | grep -aq "lifts"; then py "d.key('server','RightMouseButton',0.15)"; sleep 1.5; py "d.teleport('client',0,-1000,90)" ; fi
  done
}

# Canister prompts: full aimed at nothing, a full revive, then empty aimed at the woken client and at nothing (shots + E)
canprompts() {
  echo "== canprompts $TAG"; fresh; local M=$(mark)
  py "d.teleport('client',${CANX:-30},${CANCY:--660},90); d.teleport('server',150,-560,0)"; sleep 2
  local i; for i in 1 2 3 4 5 6; do py "d.look_at('server',(186,${CANY:--525},66))"; sleep 0.2; rend Server; py "d.key('server','LeftMouseButton',0.2)"; sleep 1; tail -n +$M $LOG | grep -aq "grabbed AirCanister" && break; done
  py "d.teleport('server',${CANX:-30}+30,${CANCY:--660}+100,250)"; sleep 0.8; py "d.set_view('server',60,90)"; sleep 0.3; rend Server; cap2 v2r3_can_full_nobody_$TAG >/dev/null
  $B "server|Blackout $C"; sleep 2.2
  for i in 1 2 3; do v2py "v2.look_body('server')"; sleep 0.2; rend Server; local m=$(mark); py "d.key('server','E',2.6)"; sleep 3.2; tail -n +$m $LOG | grep -aq "woke up" && break; done
  sleep 2.5; v2py "v2.look_body('server', dz=40)"; sleep 0.3; rend Server; cap2 v2r3_can_empty_aimed_$TAG >/dev/null
  local m=$(mark); py "d.key('server','E',0.4)"; sleep 1; echo "empty, aimed: $(tail -n +$m $LOG | grep -a "Use begin" | grep -av Bridge | cut -c40-200 | tail -1)"
  py "d.set_view('server',60,90)"; sleep 0.3; rend Server; cap2 v2r3_can_empty_nobody_$TAG >/dev/null
  tail -n +$M $LOG | grep -a "grabbed Air\|starts giving\|Use complete\|woke up\|woozy\." | grep -av "Bridge\|Cmd:" | cut -c12-24,40-170
}

# Toss and set-down by client 2: the body's path after release (sampled), its rest distance from the carrier and the slide
tossdown() {
  echo "== tossdown $TAG"; local how
  for how in toss setdown; do
    fresh; py "d.teleport('client',0,-1300,90); d.teleport('client2',-20,-1390,70); d.teleport('server',160,-1150,200)"; sleep 2.5
    $B "server|Blackout $C"; sleep 2.2; lift client2 "Client 2" || continue; sleep 1; py "d.set_view('client2',0,90)"; sleep 0.4
    v2py "v2.sample('T4_${how}_$TAG', 4)"; sleep 0.3; local M=$(mark)
    if [ $how = toss ]; then py "d.key('client2','RightMouseButton',0.7)"; else py "d.key('client2','RightMouseButton',0.15)"; fi
    sleep 4.2; tail -n +$M $LOG | grep -a "off .*shoulder" | grep -av Bridge | cut -c12-24,40-200 | head -2
    python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/toss_stats.py /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals2/data/T4_${how}_$TAG.csv "$(pyv "'%.1f %.1f' % (lambda l: (l.x, l.y))($C2PY.get_actor_location())")"
  done
}

# reach4: like reach, but a fresh blackout for every gap (the 15 s clock runs out over a long sweep)
reach4() {
  echo "== reach4 $TAG"; local gap
  for gap in ${GAPS:-130 140 150 270 300 330}; do
    fresh; py "d.teleport('client',0,-1000,90); d.teleport('server',0,-1600,90)"; sleep 1.5; $B "server|Blackout $C"; sleep 2.5
    local cy=$(python -c "print(-1000 - $gap - 68)"); py "d.teleport('server',0,$cy,90)"; sleep 0.8
    local b=$(pyv "'%.0f,%.0f' % (v2.P['Sc'].get_actor_location().x, v2.P['Sc'].get_actor_location().y)")
    v2py "v2.look_body('server')"; sleep 0.2; rend Server; cap2 v2r4_reach_${gap}_$TAG >/dev/null
    local m=$(mark) t; for t in 1 2 3; do v2py "v2.look_body('server')"; sleep 0.2; rend Server; py "d.key('server','RightMouseButton',0.3)"; sleep 0.8; tail -n +$m $LOG | grep -aq "lifts\|can't lift" && break; done
    echo "gap $gap (body at $b, host y $cy): $(tail -n +$m $LOG | grep -a "lifts\|can't lift" | grep -av Bridge | cut -c60-160 | head -1)"
    tail -n +$m $LOG | grep -aq "lifts" && { py "d.key('server','RightMouseButton',0.15)"; sleep 1.2; }
  done
}
