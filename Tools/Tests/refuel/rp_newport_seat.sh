#!/bin/bash
# 18 Dec: the fuel port moved to X -184 (port side of the dock ring). A real refuel at the depot berth with the 12 m hose,
# after a real flight (rp_setup's MissionJump leaves the home nozzle plugged in the port, which blocks the depot nozzle;
# in play the home nozzle is popped at the home dock and stays there): MissionStart, both aboard, PreflightAllDone (pops
# the home nozzle), LaunchNow, AUTO flight to the depot, CargoToZone + SignDelivery; then the client takes the depot nozzle, walks it to the port and plugs in, braces; host holds the
# pump handle to FULL; client pulls the nozzle and hangs it up; Depart (debug). Expect "plugged"/seated lines, Tank FULL,
# no spill, no hose-rip fee. Shots rp_np_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel/rp_lib.sh
$B "@py|import cargo_driver as d; d._lookers.pop('server',None); d._lookers.pop('client',None)" "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
$B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel'); import importlib, rp; importlib.reload(rp)" "server|NavField template"; sleep 0.5
M0=$(wc -l < $LOG)
$B "server|MissionStart Cargo"; sleep 1.5
$B "@py|import cargo_driver as d; d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)"; sleep 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M0 "Phase.*Unload" 260; sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "@py|import pf_driver as p; p.go('server','AR_DoorButton_Outside_Depot')"; sleep 1.2
$B "@py|import pf_driver as p, cargo_driver as d; a=p.actor(d.pc('server'),'PF_FuelNozzle'); p.log('home nozzle at %s' % a.get_actor_location())"; sleep 0.5
M=$(wc -l < $LOG); mark NP_start
take_nozzle client 1.5
plug_in client 7 207   # aim 22 cm over the port centre: the held nozzle hangs low (as rp2_S1)
$B "@py|import rp; rp.state('NP plugged'); rp.hose_dist and rp.log('hose %s' % rp.hose_dist('server'))"; sleep 0.5
$S/refuel/rp_cap.sh rp_np_plugged >/dev/null
$B "@py|import rp; rp.auto_brace('client', 2.0, aim_at=($PX,-400,185))"
M2=$(wc -l < $LOG)
pump server 50
waitlog $M2 "Tank FULL" 70
$B "@py|import rp; rp.auto_brace(None); rp.state('NP full')"; sleep 0.3
pull_out client
holster client
$B "@py|import rp; rp.state('NP holstered')"; sleep 0.5
$B "server|Depart"; sleep 4
$B "server|MissionStatus"; sleep 1
mark NP_END
tail -n +$M $LOG | grep -a "plugged\|seated\|Seated\|Tank FULL\|spill\|Fee recorded\|hose\|Hose\|holster\|STATE\|TIMEOUT\|Phase" | grep -av "Bridge\]" | cut -c1-30,40-260
