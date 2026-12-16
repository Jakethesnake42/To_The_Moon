#!/bin/bash
# Retest S1 + S6: client plugs the depot nozzle in by hand (spout tip at the port mouth, not floating), host pumps,
# nobody braces: pop direction outward (tracked), spill 92. Cable checks at the home dock and at the depot.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel/rp_lib.sh
$B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/preflight'); sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/arrival'); sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel'); import importlib, cargo_driver as d; d.install(); import rp; importlib.reload(rp)" "server|MissionStart Cargo"; sleep 2
$B "@py|import rp; rp.cable('home dock')"; sleep 0.5
$B "@py|import cargo_driver as d; d.teleport('server',-200,300,90); d.set_view('server',0,60); d.teleport('client',0,0,120); d.set_view('client',0,110)"; sleep 1.5
$S/refuel/rp_cap.sh rp2_S6_home_dock_no_cable >/dev/null
$R/rp_setup.sh
$B "@py|import rp; rp.cable('depot open')"; sleep 0.5
mark S1_start
take_nozzle client 1.5
$B "@py|import cargo_driver as d; d.teleport('server',300,-150,-150); d.set_view('server',-5,-150)"; sleep 0.5
$S/refuel/rp_cap.sh rp2_S6_cable_carried >/dev/null
$B "@py|import rp; rp.cable('carried')"; sleep 0.5
plug_in client 7 ${AIMZ:-207}
$B "@py|import rp; rp.state('S1 plugged'); rp.tip('S1 seated')"; sleep 0.5
$B "@py|import cargo_driver as d; d.teleport('client',220,-250,-150); d.set_view('client',-5,-130); d.teleport('server',20,-250,-30); d.set_view('server',-5,-50)"; sleep 1.5
$S/refuel/rp_cap.sh rp2_S1_seated_tip_in_port >/dev/null
M=$(wc -l < $LOG)
$B "@py|import rp; rp.track(14, 0.05, 'S1_pop')"
pump server 25
waitlog $M "NTRACK END S1_pop" 30
$B "@py|import rp; rp.state('S1 popped')"; sleep 0.5
$B "@py|import cargo_driver as d; d._lookers.pop('client',None)"
$B "server|RefuelFill 100"; sleep 1
depart server 1.4 client; sleep 4
$B "server|PayoutStatus"; sleep 1
mark S1_END
