#!/bin/bash
# Shared bash helpers for the stage 5/6 scripts (source it). Positions are Lvl_CargoRun's depot berth.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; R=$S/refuel
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
# the ship's fuel port X (PF_FuelPort): -184 since 18 Dec (port side of the dock ring; it was 120). Y -400, Z 185.
PX=${PX:--184}
waitlog() { local n=$1 pat=$2 t=${3:-60}; for i in $(seq 1 $((t*10))); do tail -n +$n $LOG | grep -q "$pat" && return 0; sleep 0.1; done; echo "TIMEOUT waiting for $pat"; return 1; }
mark() { $B "@py|import rp; rp.log('== $1')"; sleep 0.3; }
# who takes the depot nozzle out of the holster (Grab)
take_nozzle() { $B "@py|import cargo_driver as d; d.teleport('$1',-280,350,90)"; sleep ${2:-1.2}; $B "@py|import cargo_driver as d; d.look_at('$1',(-280,455,125),keep=True)"; sleep 0.6; $B "@py|import cargo_driver as d; d.key('$1','LeftMouseButton')"; sleep 1.0; $B "@py|import cargo_driver as d; d._lookers.pop('$1',None)"; }
# carry it to the port and walk the spout in (aims at the port centre)
plug_in() { $B "@py|import cargo_driver as d; d.walk('$1',$PX,-170,look='forward',timeout=9)"; sleep 7.5; $B "@py|import cargo_driver as d; d.look_at('$1',($PX,-400,${3:-185}),keep=True); d.walk('$1',$PX,-300,speed=0.25,timeout=8)"; sleep ${2:-7}; }
# pull the seated nozzle out (Grab while looking at it)
pull_out() { $B "@py|import cargo_driver as d; d.look_at('$1',($PX,-360,172),keep=True)"; sleep 0.6; $B "@py|import cargo_driver as d; d.key('$1','LeftMouseButton')"; sleep 1.0; $B "@py|import cargo_driver as d; d._lookers.pop('$1',None)"; }
# carry it back and hang it on the holster
holster() { $B "@py|import cargo_driver as d; d.walk('$1',-280,300,look='forward',timeout=10)"; sleep 9; $B "@py|import cargo_driver as d; d.look_at('$1',(-280,480,110),keep=True); d.walk('$1',-280,420,speed=0.2,timeout=8)"; sleep 5; $B "@py|import cargo_driver as d; d._lookers.pop('$1',None)"; }
# host on the pump handle for <s> seconds (continuous hold)
pump() { $B "@py|import pf_driver as p; p.go('$1','RP_PumpHandle')"; sleep 1.2; $B "@py|import pf_driver as p; p.use('$1','RP_PumpHandle',$2)"; }
# both aboard, <name> turns the key for <hold> s
depart() { $B "@py|import cargo_driver as d, pf_driver as p; d._lookers.pop('client',None); d._lookers.pop('server',None); d.teleport('$3',0,-900,90); p.go('$1','PF_LaunchKey')"; sleep 1.5; $B "@py|import pf_driver as p; p.use('$1','PF_LaunchKey',$2)"; }
# pick the depot nozzle up wherever it lies (skipped if already holding something)
regrab() { $B "@py|import rp, cargo_driver as d; z=rp.nozzle('server').get_actor_location(); (not rp.holding('$1')) and d.teleport('$1', z.x, z.y+90, -90)"; sleep 1.5
  $B "@py|import rp, cargo_driver as d; z=rp.nozzle('server').get_actor_location(); (not rp.holding('$1')) and d.look_at('$1',(z.x,z.y,z.z+5),keep=True)"; sleep 0.8
  $B "@py|import rp, cargo_driver as d; (not rp.holding('$1')) and d.key('$1','LeftMouseButton')"; sleep 1.2
  $B "@py|import cargo_driver as d; d._lookers.pop('$1',None)"; }
