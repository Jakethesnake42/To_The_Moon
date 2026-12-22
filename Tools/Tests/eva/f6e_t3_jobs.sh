#!/bin/bash
# F6e-1 test 3: STATION HOLD and the outside jobs (client outside, clipped; a manual Cruise; TAG = lag level).
# a) CabinPort dent, mallet, hold ON: 5 hits 1 s apart; offset from the anchor 0.3 s and 0.9 s after each hit (nudge,
#    settle), corrections. b) a new dent, hold OFF: 3 hits; speed after each (about 20 cm/s more each), drift.
# c) ThrusterLeft bent, pry bar floating with the hold OFF (no rail, no brace): hint, no progress. e) grab the door-arch
#    rail (LMB held), pry 2 s: part of the bend, no kick. d) floating with the hold ON, pry the rest: progress.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e_lib.sh
loadf6e
T=${TAG:-l0}; M=$(mark); echo "MARK $M"
$B "server|p.NetShowCorrections 1" "client|p.NetShowCorrections 1" "client|ttm.Eva.JetDebug 1"
$B "client|EvaJets 100"; sleep 0.5
# ---- a) mallet, hold on
$B "server|ShipDamage CabinPort Dented"; sleep 1
$B "client|EvaHold off"; sleep 0.3; py "f6b.stand('client','CabinPort',95,0,0)"; sleep 0.3; $B "client|EvaHold on"; sleep 0.5
$B "client|RepairGive Mallet"; sleep 1.5; py "f6b.look('client','CabinPort')"; sleep 2; py "f6e.ref('client','${T}MH')"; A=$(mark); ej client | grep -a "hold" | sed 's/.*jets/jets/' | cut -c1-120
for i in 1 2 3 4 5; do py "d.key('client','E',0.15)"; sleep 0.3; py "f6e.snap('${T}MH','hit$i +0.3s')"; sleep 0.6; py "f6e.snap('${T}MH','hit$i +0.9s')"; [ $i = 3 ] && cape f6e_${T}_hold_dent; sleep 0.1; done
sleep 1.5; py "f6e.snap('${T}MH','settled')"; echo "MALLET HOLD ON corrections $(cc $A) [$(ccl $A)]"
ej client | grep -a "jets" | sed 's/.*jets/jets/' | cut -c1-110
# ---- b) mallet, hold off
$B "server|ShipDamage CabinPort Dented"; sleep 1
py "f6b.stand('client','CabinPort',95,0,0)"; sleep 1; py "f6b.look('client','CabinPort')"; $B "client|EvaHold on"; sleep 3; $B "client|EvaHold off"; sleep 1.0
py "f6e.ref('client','${T}MF')"; A=$(mark); py "f6e.snap('${T}MF','before the hits')"
for i in 1 2 3; do py "d.key('client','E',0.15)"; sleep 0.5; py "f6e.snap('${T}MF','hit$i +0.5s')"; sleep 0.5; py "f6e.snap('${T}MF','hit$i +1.0s')"; py "f6b.look('client','CabinPort')"; done
sleep 1; py "f6e.snap('${T}MF','after 3 hits +1.5s')"; cape f6e_${T}_holdoff_drift; echo "MALLET HOLD OFF corrections $(cc $A) [$(ccl $A)]"
# ---- c) pry, floating, hold off
$B "client|EvaHold on"; sleep 2.5; $B "client|EvaHold off"; sleep 0.5
$B "server|ShipDamage ThrusterLeft Broken"; sleep 1
py "import usetrace as u; u.put_still('client',-260,-460,0); d.look_at('client',(-233,-520,55),keep=True)"; sleep 1.5
$B "client|RepairGive PryBar"; sleep 1.2; py "f6b.look('client','ThrusterLeft',20,0,0)"; sleep 0.5
P0=$(mark); py "f6b.track(lambda: f6b.pod_tip('Port'), 4.0, 0.5, '${T}PRYOFF')"; py "d.key('client','E',3.5)"; sleep 0.4; py "r=d.pc('client').get_control_rotation(); d.turn('client', r.yaw, 0.6, r.pitch - 20)"; sleep 1.2; cape f6e_${T}_pry_holdoff; sleep 2.5
echo "PRY HOLD OFF:"; sed -n "${P0},\$p" $LOG | grep -a "${T}PRYOFF\|leverage\|Use begin\|Use complete\|refused" | grep -av "Bridge\]" | cut -c40-230 | head -8
# ---- e) pry on the rail
$B "client|EvaHold off"; sleep 0.3
py "import usetrace as u; u.put_still('client',-260,-460,0); d.look_at('client',(-233,-520,55),keep=True)"; sleep 1
py "d.key('client','LeftMouseButton',5.0)"; sleep 1.2; ej client | grep -a "move" | sed 's/.*braced/braced/' | cut -c1-80
py "f6b.look('client','ThrusterLeft',20,0,0)"; sleep 0.5; py "f6e.ref('client','${T}PR')"
P2=$(mark); py "f6b.track(lambda: f6b.pod_tip('Port'), 5.0, 0.5, '${T}PRYRAIL')"; py "d.key('client','E',2.0)"; sleep 0.4; py "r=d.pc('client').get_control_rotation(); d.turn('client', r.yaw, 0.6, r.pitch - 20)"; sleep 0.6; py "f6e.snap('${T}PR','pull +1s')"; sleep 1.5; py "f6e.snap('${T}PR','after the partial pry')"; sleep 3
echo "PRY RAIL:"; sed -n "${P2},\$p" $LOG | grep -a "${T}PRYRAIL\|leverage\|Use begin\|Use complete\|refused\|Job ThrusterLeft\|recoil\|Recoil" | grep -av "Bridge\]" | cut -c40-230 | head -12
# ---- d) pry, hold on
py "import usetrace as u; u.put_still('client',-260,-460,0); d.look_at('client',(-233,-520,55),keep=True)"; sleep 1
$B "client|EvaHold on"; sleep 2.5; ej client | grep -a jets | sed 's/.*jets/jets/' | cut -c1-120; py "f6b.look('client','ThrusterLeft',20,0,0)"; sleep 0.5; py "f6e.ref('client','${T}PH')"
P1=$(mark); py "f6b.track(lambda: f6b.pod_tip('Port'), 5.0, 0.5, '${T}PRYON')"; py "d.key('client','E',4.5)"; sleep 0.4; py "r=d.pc('client').get_control_rotation(); d.turn('client', r.yaw, 0.6, r.pitch - 20)"; sleep 1.2; ej client | grep -a "jets\|Job Thr" | sed 's/.*\(jets\|Job\)/\1/' | cut -c1-120; cape f6e_${T}_pry_hold; sleep 3.5; py "f6e.snap('${T}PH','after the pry')"
echo "PRY HOLD ON:"; sed -n "${P1},\$p" $LOG | grep -a "${T}PRYON\|leverage\|Use begin\|Use complete\|refused\|Job ThrusterLeft" | grep -av "Bridge\]" | cut -c40-230 | head -12
echo "== snaps"; sed -n "${M},\$p" $LOG | grep -a "\[F6E\] ${T}M[HF] SNAP\|\[F6E\] ${T}P[HR] SNAP\|recoil\|Recoil" | grep -av "Bridge\]" | cut -c50-230
echo "DONE $(mark)"
