#!/bin/bash
# F6d test 6 (PIE 2P, Lvl_CargoRun): the review shots. Host Shuttle Orange, client Cobalt Blue.
#  1 uniforms indoors (both suit off, facing each other in the hold): collar and cuffs
#  2 first-person gloves (both suited, looking a little down)
#  3 lmanual, both outside at the port cabin job, facing each other: two suits in two colours
#  4 host back in, pilot seat, the monitor on AUTO following the client outside
# Shots f6d_shot_*_{server,client1,both}.png. Set SEATED=1 if the host starts in the pilot seat.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
loadf6b; $B "@py|import importlib, f6d; importlib.reload(f6d)"; sleep 0.5
F="import f6d, f6b"
M=$(mark); echo "MARK $M"
[ "${SEATED:-0}" = "1" ] && { py "p.use('server','FD_PilotSeat')"; sleep 1.5; }
$B "server|EvaColour orange"; sleep 0.3; $B "client|EvaColour blue"; sleep 0.3
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 1.5
py "d.teleport('server',-40,-1050,90); d.teleport('client',-40,-880,-90)"; sleep 1.2
py "d.look_at('server',(-40,-880,150)); d.look_at('client',(-40,-1050,150))"; sleep 1.0; capl f6d_shot_uniforms
$B "server|EvaSuit on" "client|EvaSuit on"; sleep 2.0
py "d.look_at('server',(-40,-880,150)); d.look_at('client',(-40,-1050,150))"; sleep 1.0; capl f6d_shot_suited_in
py "d.set_view('server',-30,0); d.set_view('client',-30,180)"; sleep 1.0; capl f6d_shot_fpgloves
lmanual >/dev/null
$B "server|EvaOut"; sleep 1.0; $B "client|EvaOut"; sleep 1.0
py "$F; f6b.stand('server','CabinPort',170,10,-90); f6b.stand('client','CabinPort',170,10,90)"; sleep 0.8
py "$F; a=d.server_pawn('server').get_actor_location(); b=d.server_pawn('client').get_actor_location(); d.look_at('server',(b.x,b.y,b.z+40), keep=True); d.look_at('client',(a.x,a.y,a.z+40), keep=True)"; sleep 1.5
capl f6d_shot_suits_out
$B "server|EvaIn"; sleep 2.0
py "d.teleport('server',-58,-2400,-90)"; sleep 1.0; py "p.use('server','FD_PilotSeat')"; sleep 1.5
py "$F; f6b.stand('client','CabinPort',150,0,0); d.look_at('server',(-153,-2572,95), keep=True)"; sleep 3.0
capl f6d_shot_monitor_live
$B "server|EvaStatus"; sleep 0.5
$B "client|EvaIn"; sleep 2.0
tail -n +$M $LOG | grep -a "Hull cam\|outside at\|EvaIn\|EvaOut\|refused" | grep -av "Bridge\]" | cut -c1-30,40-260
