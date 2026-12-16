#!/bin/bash
# Stage 3 retest R2: pawn-wall trust sweep at 200 ms + 2%. Door open in Cruise, client shoves outward with a loose crate
# behind it; then the same against the shut leaf; then crate pushing in the hold.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; P="import pf_driver as p, cargo_driver as d, pf3"
$S/preflight/pf_setup.sh; $S/preflight/pf2_ready.sh nodoor nostrap1 nostrap2
$B "@py|$P; p.place('C-01',-150,-700,90); d.teleport('client',100,-1000,90); d.teleport('client2',-100,-1100,90)"; sleep 1
$B "server|LaunchNow"; sleep 14
$S/net_lag.sh 200 2; for w in client2; do $B "$w|Net PktLag=200" "$w|Net PktLoss=2"; done; sleep 1
# 1) open doorway: client against the wall, a loose crate pushed in behind it by the draft
$B "@py|$P; d.teleport('client',0,-440,90); p.place('C-02',0,-560,90)"; sleep 1
$B "@py|$P; pf3.sample(('client',),16,0.05,'open doorway push+strafe')"; sleep 0.2
$B "@py|$P; d.walk('client',0,-150,look='forward',timeout=4)"; sleep 4.3
$B "@py|$P; d.walk('client',85,-150,look='forward',timeout=4)"; sleep 4.3
$B "@py|$P; d.walk('client',-85,-150,look='forward',timeout=4)"; sleep 4.3
$S/preflight/cap3.sh pf3_R2_pawnwall_lag200; sleep 3
# 2) the shut leaf
$B "@py|$P; d.stop(); p.go('server','PF_DoorButton_Inside')"; sleep 0.8; $B "@py|$P; p.use('server','PF_DoorButton_Inside',0.2)"; sleep 3
$B "@py|$P; d.stop('server'); d.teleport('server',-100,-900,90); d.teleport('client',0,-450,90); p.place('C-02',0,-560,90)"; sleep 1
$B "@py|$P; pf3.sample(('client',),12,0.05,'shut leaf push+strafe')"; sleep 0.2
$B "@py|$P; d.walk('client',0,-150,look='forward',timeout=4)"; sleep 4.3
$B "@py|$P; d.walk('client',85,-150,look='forward',timeout=4)"; sleep 4.3
$B "@py|$P; d.walk('client',-85,-150,look='forward',timeout=3)"; sleep 4
# 3) crate pushing in the hold
$B "@py|$P; d.stop(); p.place('C-02',0,-900,90); p.place('C-03',60,-1100,0); d.teleport('client',0,-1250,90)"; sleep 1
$B "@py|$P; d.walk('client',0,-600,look='forward',timeout=5)"; sleep 5.5
$B "@py|$P; d.walk('client2',60,-700,look='forward',timeout=5)"; sleep 5.5
$S/net_lag.sh 0 0; $B "client2|Net PktLag=0" "client2|Net PktLoss=0"; sleep 0.5
$B "server|LaunchStatus" "server|MissionStatus"; sleep 0.5
