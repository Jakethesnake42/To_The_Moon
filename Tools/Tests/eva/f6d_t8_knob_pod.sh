#!/bin/bash
# F6d walls review 2 (PIE 2P, Lvl_CargoRun, nobody outside): the Hull-O-Vision selector on its new pod right of the
# monitor (console socket HullCamSelector, world about (-141,-2596,116)). Host in the pilot seat looks at the pod (about
# 47 deg left, 20 deg down) and turns the knob through all five channels (real Use); a shot each on both machines (the
# client stands at the pilot's shoulder looking at the same pod). Then the radar RANGE knob: host turns it twice, the
# "[Deck] Radar range" lines must go FAR -> NEAR -> FAR. Shots Saved/Shots/ShipLayout/tests/f6d_pod_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
loadf6b; $B "@py|import importlib, f6d; importlib.reload(f6d)"; sleep 0.5
F="import f6d"; POD="(-141,-2596,112)"
M=$(mark); echo "MARK $M"
$B "client|EvaSuit off" "server|EvaSuit off"; sleep 1.0
py "d.teleport('server',-58,-2400,-90); d.teleport('client',-10,-2470,-90)"; sleep 1.0
py "p.use('server','FD_PilotSeat')"; sleep 2.0
py "d.look_at('server',$POD, keep=True); d.look_at('client',$POD, keep=True)"; sleep 0.6
py "pc=d.pc('server'); l,r=pc.get_player_view_point(); d.log('[POD] pilot view at the pod: pitch %.1f yaw %.1f (yaw left of ahead %.1f)' % (r.pitch, r.yaw, -90-r.yaw))"
py "$F; f6d.knobs('P0')"; sleep 0.5; capl f6d_pod_0
for i in 1 2 3 4 5; do
  py "p.use('server','FD_HullCamSelector')"; sleep 0.3; py "$F; f6d.knobs('P$i')"; sleep 1.0
  py "d.look_at('server',$POD, keep=True); d.look_at('client',$POD, keep=True)"; sleep 0.3; capl f6d_pod_$i; done
py "p.use('client','FD_HullCamSelector')"; sleep 0.3; py "$F; f6d.knobs('PC')"; sleep 1.0; capl f6d_pod_client_turn
# radar RANGE knob
py "ks=[a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server').get_world(), unreal.RadarRangeKnob)]; d.log('[POD] range knobs %s' % [(k.get_actor_label() or k.get_name(), str(k.get_actor_location())) for k in ks])"
RK=FD_RadarKnob   # the one RadarRangeKnob in the level
echo "RANGE KNOB $RK"
for i in 1 2; do
  py "a=p.actor(d.pc('server'),'$RK'); d.look_at('server',(a.get_actor_location().x,a.get_actor_location().y,a.get_actor_location().z+3), keep=True)"; sleep 0.5
  py "p.use('server','$RK')"; sleep 1.2; capl f6d_pod_range_$i; done
tail -n +$M $LOG | grep -a "KNOB\|\[POD\]\|Selector to\|Radar range\|Use begin\|refused" | grep -av "Bridge\]" | cut -c1-30,40-300
