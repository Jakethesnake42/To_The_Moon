#!/bin/bash
# D1: launch dents with ImpactSpeedScale 10. Six ShipShake 1 runs at the home dock (Boarding), door shut, all four crate
# types loose mid-hold (ImpactDebug on); crates put back and repaired (MissionStart) between runs.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh
P="import pf_driver as p, cargo_driver as d, ar"
$B "server|cargo.Crate.ImpactDebug 1"
for r in 1 2 3 4 5 6; do
  $B "server|MissionStart Cargo"; sleep 2
  $B "server|CargoToHold All"; sleep 1.5
  if [ $r == 1 ]; then $B "@py|$P; p.go('server','PF_DoorButton_Inside')"; sleep 1.2; $B "@py|$P; p.use('server','PF_DoorButton_Inside',0.2)"; sleep 3; fi
  $B "@py|import pf_driver as p; p.place('C-01',-120,-1100); p.place('C-02',120,-1100,90); p.place('C-03',-120,-1300,90); p.place('C-04',100,-1300,90); p.place('CART',140,-1400,90)"; sleep 2.5
  $B "@py|$P; d.teleport('server',-150,-1450,90); d.teleport('client',150,-1450,90)"; sleep 1
  $B "@py|import ar; ar.log('== D1 run $r')" "server|ShipShake 1"; sleep 14
  $B "server|CrateStatus"; sleep 0.8
  [ $r == 1 ] && $S/refuel/rp_cap.sh rp1_D1_after_shake >/dev/null
done
$B "server|cargo.Crate.ImpactDebug 0"
$B "@py|import ar; ar.log('== D1 END')"
