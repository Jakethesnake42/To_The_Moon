#!/bin/bash
# Stage 4 retest Q1 + Q2 at the home dock (Boarding): door shut by hand, nothing strapped.
# Q1: ShipBrake with all four crates and the cart loose mid-hold, tracked at 0.1 s (slide toward the nose, tilt, final gaps).
# Q2: three ShipShake 1 runs with all four types loose (ImpactDebug on); crates put back between runs.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh; A=$S/arrival
LOG=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
P="import pf_driver as p, cargo_driver as d, ar"
$B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/preflight'); sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/arrival'); import importlib, pf_driver as p; importlib.reload(p); import cargo_driver as d; d.install(); import ar; importlib.reload(ar)" "server|cargo.Crate.ImpactDebug 1" "server|MissionStart Cargo"; sleep 2
$B "server|CargoToHold All"; sleep 1.5
$B "@py|$P; p.go('server','PF_DoorButton_Inside')"; sleep 1.2
$B "@py|$P; p.use('server','PF_DoorButton_Inside',0.2)"; sleep 3
place() { $B "@py|import pf_driver as p; p.place('C-01',-120,-650); p.place('C-02',120,-650,90); p.place('C-03',-120,-900,90); p.place('C-04',100,-950,90); p.place('CART',0,-1150,90)"; sleep 2; }
place
$B "@py|$P; d.teleport('server',-150,-1450,90); d.teleport('client',150,-1450,90)"; sleep 1.5
echo "== Q1 from $(wc -l < $LOG)"
$B "@py|$P; ar.track_dock(10.0, 0.1, ids=('C-01','C-02','C-03','C-04','CART'), tag='Q1_brake')" "server|ShipBrake"; sleep 11
$A/ar_cap.sh ar2_Q1_after_brake >/dev/null
for r in 1 2 3; do
  $B "@py|import pf_driver as p; p.place('C-01',-120,-1100); p.place('C-02',120,-1100,90); p.place('C-03',-120,-1300,90); p.place('C-04',100,-1300,90); p.place('CART',140,-1400,90)"; sleep 2.5
  echo "== Q2 run $r from $(wc -l < $LOG)"
  $B "@py|import ar; ar.log('== Q2 run $r')" "server|ShipShake 1"; sleep 14
  $B "server|CrateStatus"; sleep 0.5
done
echo "== Q2 end $(wc -l < $LOG)"
