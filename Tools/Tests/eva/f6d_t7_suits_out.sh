#!/bin/bash
# F6d test 7 (PIE 2P, Lvl_CargoRun): the outside colour shot. lmanual, both out (host Shuttle Orange, client Cobalt),
# floated 2.6 m apart off the port cabin job, each looking at the other's chest. Then both in. Shot f6d_shot_suits_out2.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
loadf6b
lmanual >/dev/null
$B "server|EvaOut"; sleep 1.0; $B "client|EvaOut"; sleep 1.0
py "import f6b; f6b.stand('server','CabinPort',200,-20,-130); f6b.stand('client','CabinPort',200,-20,130)"; sleep 0.6
py "a=d.server_pawn('server').get_actor_location(); b=d.server_pawn('client').get_actor_location(); d.look_at('server',(b.x,b.y,b.z), keep=True); d.look_at('client',(a.x,a.y,a.z), keep=True)"; sleep 1.2
capl f6d_shot_suits_out2
$B "server|EvaIn" "client|EvaIn"; sleep 1.5
