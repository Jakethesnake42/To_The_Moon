#!/bin/bash
# Cabin refit round 2: the ReelDial reels (Docs/ShipLayout_Plan.md 19, art Review 2). Manual passenger Cruise (lmanual),
# the client outside on reel 1, put about 10 m out on the port flank. Then, with the HUD off:
#  - the host at each bulkhead reel's operator spot (1 m in front of the dial, standing eye height) looking at it:
#    shots r2_reel<N>_op; DIAL lines: view angle off the dial normal, round ratio |cos| (pass >= 0.75)
#  - the host in the hold aisle (X 40) looking at the LIFE RING reel: r2_lifering_op
#  - LINE lines: each reel's LineExit socket vs the nearest rope / tether point (both machines)
#  - the host cranks reel 1 for 4 s (r2_reel1_crank), the client's tether before and after
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/refit_lib.sh
[ "${SKIPGO:-0}" = "1" ] || RUN=Passenger lmanual >/dev/null
loadlt; $B "@py|import importlib, usetrace, refit_js; importlib.reload(usetrace); importlib.reload(refit_js)"; P="$P, refit_js"
M=$(mark); echo "MARK $M"
$B "client|EvaOut"; sleep 1.5
py "import usetrace as u; u.put_still('client', ${WX:--300}, ${WY:--1300}, 250)"; sleep 3; $B "client|EvaStatus"; sleep 0.5
py "refit_js.lines('server','out'); refit_js.lines('client','out')"; sleep 1
$B "server|MissionHUD toggle"; sleep 0.3
OP="r=[a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.EvaTetherReel) if a.get_actor_label()=='EVA_Reel_NN'][0]; nd=refit_js._comp(r,'NeedleMesh').get_world_location(); d._lookers.clear(); d.teleport('server', nd.x, nd.y - 100, 90); d.look_at('server', (nd.x, nd.y, nd.z), keep=True)"
for n in 1 2; do py "${OP//NN/$n}"; sleep 2; py "refit_js.dial_view('server','reel$n')"; capr r2_reel${n}_op; done
py "r=unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.LifeRingReel)[0]; nd=refit_js._comp(r,'NeedleMesh').get_world_location(); d._lookers.clear(); d.teleport('server', 40, nd.y, 0); d.look_at('server', (nd.x, nd.y, nd.z), keep=True)"; sleep 2
py "refit_js.dial_view('server','lifering')"; capr r2_lifering_op
$B "server|MissionHUD toggle"; sleep 0.3
echo "== crank reel 1"; py "d._lookers.clear(); r=[a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.EvaTetherReel) if a.get_actor_label()=='EVA_Reel_1'][0]; l=r.get_actor_location(); d.teleport('server', l.x + 50, l.y - 130, 90)"; sleep 1
$B "client|EvaStatus"; py "f6.use('server','EVA_Reel_1',4.0,'Crank')"; sleep 2; capr r2_reel1_crank; sleep 3; $B "client|EvaStatus"; sleep 1
tail -n +$M $LOG | grep -a "\[JS\] DIAL\|\[JS\] LINE\|EvaStatus: \|starts cranking\|stops cranking\|Use begin.*Reel\|[Bb]locked\|hit" | grep -av "Bridge\]" | cut -c40-400
