#!/bin/bash
# Layout (a) + physics-netcode: CYCLE out and in through the rear door, every refusal, the pawn wall, no draft.
# Client in the hold, host in the cabin. Manual Cruise at throttle 0 (AUTO docks too soon for the whole list). Run with lag set (net_lag.sh 100 2) for the 2-player pass.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lmanual
M=$(mark); echo "MARK $M"
TRK="import unreal; cs=d.crates(d.pc('server')); ex=[a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server').get_world(), unreal.Actor) if 'Extinguisher' in a.get_class().get_name()]; f6.log('TRACK ' + ' '.join('%s(%.0f,%.0f,%.0f)' % (k, v.get_actor_location().x, v.get_actor_location().y, v.get_actor_location().z) for k, v in sorted(cs.items())) + ' | ' + ' '.join('%s(%.0f,%.0f,%.0f)' % (e.get_name()[-6:], e.get_actor_location().x, e.get_actor_location().y, e.get_actor_location().z) for e in ex))"
echo "STEP1 inner open $(mark)"; py "d.teleport('client',-150,-520,90)"; sleep 1; py "f6.use('client','EVA_CyclePanel_Hold',0.3)"; sleep 1.5
echo "STEP2 seal from hold $(mark)"; py "d.teleport('client',0,-1480,-90)"; sleep 1; py "f6.use('client','EVA_Wheel_Room',3.8)"; sleep 5
echo "STEP3 unsuited $(mark)"; py "d.teleport('client',-150,-520,90)"; sleep 1; py "f6.use('client','EVA_CyclePanel_Hold',0.3)"; sleep 1.5
echo "STEP4 suited no clip $(mark)"; $B "client|EvaSuit on"; sleep 1.5; py "f6.use('client','EVA_CyclePanel_Hold',0.3)"; sleep 1.5
echo "STEP5 clip $(mark)"; py "d.teleport('client',-60,-480,90)"; sleep 1; py "f6.use('client','EVA_DRing_1',3.5)"; sleep 4.5
py "$TRK"; py "d.teleport('server',40,-1720,90); f6.aim('server','EVA_CyclePanel_Room')"; sleep 1
echo "STEP6 cycle out $(mark)"; py "d.teleport('client',-150,-520,90)"; sleep 1; py "f6.use('client','EVA_CyclePanel_Hold',0.3)"; sleep 2.5; capl t1_cycling
waitlog $M "Outer hatch OPEN" 15; sleep 1; py "d.teleport('client',0,-700,90); d.set_view('client',0,90)"; sleep 1.2; capl t1_open; py "$TRK"; sleep 2; py "$TRK"
echo "STEP7 walk out suited $(mark)"; py "d.set_view('client',0,90); d.walk('client',0,-250,timeout=3)"; sleep 3.5; py "f6.st('out')"; sleep 0.5; capl t1_outside
echo "STEP8 unsuited at the door $(mark)"; $B "client|EvaIn"; sleep 1.5; $B "client|EvaSuit off"; sleep 2.5; py "d.teleport('client',0,-600,90); d.set_view('client',0,90)"; sleep 1
py "d.walk('client',0,-150,timeout=5)"; sleep 5.5; py "f6.st('unsuited')"; sleep 0.5; capl t1_unsuited_wall
echo "STEP9 suit on, clip $(mark)"; $B "client|EvaSuit on"; sleep 1.5; py "d.teleport('client',-60,-480,90)"; sleep 1; py "f6.use('client','EVA_DRing_1',3.5)"; sleep 4.5; py "d.teleport('client',0,-900,-90)"; sleep 1
echo "STEP10 cycle in from cabin $(mark)"; py "d.teleport('server',40,-1720,90)"; sleep 0.8; py "f6.use('server','EVA_CyclePanel_Room',0.3)"; sleep 2; capl t1_cycle_in
waitlog $M "repressurised" 15; sleep 1
echo "STEP11 unseal from cabin $(mark)"; py "d.teleport('server',0,-1760,90)"; sleep 1; py "f6.use('server','EVA_Wheel_Hold',3.8)"; sleep 5; capl t1_unsealed
$B "server|EvaStatus server"; sleep 1.5
llog $M | head -90
echo "CORR $(corr $M)"
