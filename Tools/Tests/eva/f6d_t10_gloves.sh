#!/bin/bash
# F6d fix retest (PIE 2P, Lvl_CargoRun, in the hold): first-person gloves. Both players suited, looking 60 deg down (the arms hang low: at -35 they are out of frame) along the hold walls (yaw 0 / 180, as f6d_t6), a
# little to each side (both hands in frame), then each holding a tool (host Wrench, client Welder), then both unsuited
# (bare hands and fingers back). Shots f6d_g_{suited,tool,bare}_{server,client1,both}.png.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
loadf6b
M=$(mark); echo "MARK $M"
py "d.teleport('server',-40,-1050,90); d.teleport('client',40,-880,-90)"; sleep 1.2
$B "server|EvaSuit on" "client|EvaSuit on"; sleep 2.0
py "d.set_view('server',-60,0); d.set_view('client',-60,180)"; sleep 1.0; capl f6d_g_suited
$B "server|RepairGive Wrench" "client|RepairGive Welder"; sleep 1.5
py "d.set_view('server',-60,0); d.set_view('client',-60,180)"; sleep 1.0; capl f6d_g_tool
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 2.0
py "d.set_view('server',-60,0); d.set_view('client',-60,180)"; sleep 1.0; capl f6d_g_bare
tail -n +$M $LOG | grep -a "Suit\|suit\|RepairGive\|into your hands\|refused" | grep -av "Bridge\]" | cut -c1-30,40-260
