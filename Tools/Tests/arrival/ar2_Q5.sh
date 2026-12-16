#!/bin/bash
# Stage 4 retest Q5 at Net PktLag=200 / PktLoss=2: all four crates on the pad (1 s sign), the client presses the sign
# button in the same moment a crate is kicked off the pad. The hold should latch 3 s (1 undelivered) and complete.
# Run A: kick and press in the same frame. Run B: kick 0.15 s before the press (client still sees 4 on the pad).
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; A=$S/arrival
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
P="import pf_driver as p, cargo_driver as d, ar"
mark() { $B "@py|import ar; ar.log('== $1')"; sleep 0.3; }
setup() {
  $B "server|MissionStart Cargo"; sleep 2
  $B "server|CargoToHold All"; sleep 1.5
  $B "server|MissionJump CargoUnload"; sleep 2
  $B "server|CargoToZone All"; sleep 3
  $B "@py|$P; ar.cond('$1 pad')"; sleep 0.3
  $B "@py|$P; d.teleport('client',320,180,90); d.teleport('server',150,150,90)"; sleep 1.5
  $B "@py|$P; d.look_at('client',(320,300,146),keep=True); d.look_at('server','C-01',keep=True)"; sleep 1.5
}
$S/net_lag.sh 0 0
setup Q5A
$S/net_lag.sh 200 2; sleep 2
mark Q5A_press_and_kick
$B "@py|$P; d.key('client','E',3.8); p.kick('C-01',-1300,0,150)"; sleep 1.2
$A/ar_cap.sh ar2_Q5A_lag200_holding >/dev/null; sleep 3.5
$B "server|DeliveryStatus" "server|DeliveryReceipt"; sleep 1.5
$A/ar_cap.sh ar2_Q5A_lag200_after >/dev/null
$S/net_lag.sh 0 0; sleep 1
setup Q5B
$S/net_lag.sh 200 2; sleep 2
mark Q5B_kick_then_press
$B "@py|$P; p.kick('C-01',-1300,0,150)"; sleep 0.15
$B "@py|$P; d.key('client','E',3.8)"; sleep 4.5
$B "server|DeliveryStatus" "server|DeliveryReceipt"; sleep 1.5
$A/ar_cap.sh ar2_Q5B_lag200_after >/dev/null
$S/net_lag.sh 0 0; sleep 1
mark Q5_END
