#!/bin/bash
# Stage 12 retest B (Cruise): smooth-flight mood ticks pause while a want is open.
# All four seated + belted, launch (gyro on). In Cruise: sign off, PaxWant P-02 Drink at once. The others get +2 every 30 s;
# P-02 gets nothing while the Drink want is open. At ~40 s the host pours and serves P-02; P-02's gain resumes 30 s
# of open-free time later (~70 s). Also a pour/serve sound check in flight and a correction count. Usage: s12r_b.sh [tag]
cd $(dirname $0); source s12_lib.sh
T=${1:-b}
P="$P, s12r"
M=$(mark); echo "MARK $M"
loads12; $B "@py|import importlib, s12r; importlib.reload(s12r)"; sleep 0.5
$B "server|MissionStart Passenger"; sleep 2
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
py "d.teleport('server',-60,-1340,-90); d.teleport('client',0,-850,-90)"; sleep 1.2
$B "server|LaunchNow"
for i in $(seq 1 60); do tail -n +$M $LOG | grep -aq "Phase 5/10: Cruise" && break; sleep 0.5; done
$B "server|SeatBeltSign off"; sleep 0.3
$B "server|PaxWant P-02 Drink"; sleep 0.5
C=$(mark); echo "CRUISE at line $C"
$B "server|PaxStatus"; sleep 36
echo "--- serve P-02 (~37 s into Cruise)"
py "s12r.audiowatch(30,'$T')"; sleep 0.3
py "d.teleport('server',80,-800,0)"; sleep 1.2
py "p.use('server','PX_GibbyFizz')"; sleep 1.5
py "px.face('server','P-02',100)"; sleep 1.2
py "s12.use_pax('server','P-02',0.8)"; sleep 2.0
$B "server|PaxStatus"; sleep 1
py "d.teleport('server',-60,-1340,-90)"; sleep 1
for i in $(seq 1 100); do tail -n +$M $LOG | grep -aq "Cruise is over" && break; sleep 1; done
$B "server|PaxStatus"; sleep 1
echo "CORRECTIONS since mark: $(corr $M)"
tail -n +$M $LOG | grep -a "LogPassengers\|LogMission: Phase\|Cruise is over\|S12\|Use begin\|Use complete\|Use stop\|refus\|Total:\|SFX_\|FindTeleportSpot\|Error for\|Seat belt" | grep -v "Bridge\]\|\[Drive\]" | cut -c1-230
