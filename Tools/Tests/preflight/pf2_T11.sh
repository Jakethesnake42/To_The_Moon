#!/bin/bash
# Stage 3d T10+T11: door open at launch, C-01 lost overboard, client re-joins in Cruise (late join), sees stars,
# then MissionStart mid-flight must put everything back at the dock (lost crate back, draft off, dock shown).
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; P="import pf_driver as p, cargo_driver as d"
$S/preflight/pf_setup.sh; $S/preflight/pf2_ready.sh nodoor nostrap1
$B "@py|$P; p.place('C-01',0,-750,90); d.teleport('server',-150,-1000,90); d.teleport('client',100,-1000,90)"; sleep 1
$B "server|LaunchNow"; sleep 15
$B "server|LaunchStatus" "server|ManifestStatus" "client|reconnect"; sleep 6
$B "@py|$P; d.set_view('client',0,90); d.set_view('server',0,90)"; sleep 1.5
$S/cap_pie.sh pf2_T10_latejoin_stars_door_open >/dev/null
$B "server|MissionStart Cargo"; sleep 2
$B "server|LaunchStatus" "server|ManifestStatus" "server|MissionStatus" "client|LaunchStatus"; sleep 0.5
$B "@py|$P; d.dump('after MissionStart mid-flight')"; sleep 1
$B "@py|$P; d.teleport('server',0,-700,90); d.teleport('client',100,-700,90); d.set_view('server',-10,90); d.set_view('client',-10,90)"; sleep 1.5
$S/cap_pie.sh pf2_T11_reset_back_at_dock >/dev/null
