#!/bin/bash
# FUEL HOSE from the dock after the 18 Dec move (PF_FuelPort at (-184,-400,185), port side of the dock ring; PF_Check_Hose
# right under it at Z 132). 2P PIE, Lvl_CargoRun, run after MissionStart is fine (it starts one).
#  1 the client stands on the dock centre line 4.5 m back and looks at the ship: shot pf_hose_dock_view
#  2 the client walks up (teleport 1.3 m straight out from the port: the dock ring's simple collision is a slab at |X| 124..164 that blocks a slanted Use trace), aims at the plugged nozzle: shot pf_hose_prompt_nozzle
#    (which prompt a player gets aiming at the nozzle), then at the port plate clear of the nozzle: shot pf_hose_prompt_plate
#  3 holds Use 1.4 s on the plate: the nozzle pops out ("unplug" lines), signs FUEL HOSE on PF_Check_Hose (real Use)
#  4 (CargoToHold and ReadyToLaunch run first: the port and the check only work in Pre-flight Checks) the rest by debug (PreflightAllDone, CheckSign All), LaunchNow: there must be no hose-rip fee
# The client's PF lines and fees go to stdout.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
source $S/eva/f6b_lib.sh
P="import pf_driver as p, cargo_driver as d"
M=$(wc -l < $LOG); echo "MARK $M"
$B "server|NavField off"; sleep 0.3
$B "server|MissionStart Cargo"; sleep 2.0
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "@py|$P; d.teleport('server',60,-1000,-90); d.teleport('client',0,50,-90)"; sleep 1.2
$B "@py|$P; d.look_at('client',(-100,-400,170))"; sleep 1.0; capl pf_hose_dock_view
$B "@py|$P; d.teleport('client',-190,-270,-90)"; sleep 1.0
$B "@py|$P; d.look_at('client',(-184,-330,176), keep=True)"; sleep 1.0; capl pf_hose_prompt_nozzle
$B "@py|$P; d.look_at('client',(-170,-395,205), keep=True)"; sleep 1.0; capl pf_hose_prompt_plate
$B "@py|$P; p.use_pt('client',(-170,-395,205),1.4)"; sleep 3.0; capl pf_hose_popped
$B "@py|$P; d.stop('client'); p.use_pt('client',(-184,-388,132),0.2)"; sleep 1.5; capl pf_hose_signed
$B "@py|$P; a=p.actor(d.pc('server'),'PF_FuelNozzle'); p.log('nozzle now at %s' % a.get_actor_location())"; sleep 0.3
$B "@py|$P; d.teleport('client',-60,-1000,-90)"; sleep 1.0
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
$B "server|LaunchNow"; sleep 14
tail -n +$M $LOG | grep -a "FuelPort\|Check_Hose\|Hose\|hose\|HOSE\|nozzle\|Nozzle\|Fee recorded\|Phase [1-4]/\|Launch\b" | grep -av "Bridge\]" | cut -c1-30,40-300
