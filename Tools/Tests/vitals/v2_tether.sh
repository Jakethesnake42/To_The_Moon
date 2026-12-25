#!/bin/bash
# Stage 17 V2: a suited client on the tether (2P/3P PIE, mission in Flight, Lvl_PassengerRun): EvaOut, float out, SuitAir 5
# -> the suit tank runs out and the client blacks out on the line; jets must not fire while limp. The host cranks the reel
# (EVA_Reel_1) with the hold vented: the body comes in and stays down; then the hatch closes and the client wakes inside.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/v2r3.sh
M=$(mark); echo "MARK $M"
$B "server|Revive $C"; sleep 2; $B "client|EvaOut"; sleep 2
py "d.set_view('client',0,180)"; sleep 0.3; for i in $(seq 1 ${PUSHES:-3}); do py "d.key('client','SpaceBar',0.12)"; sleep 0.5; done; sleep 4
$B "server|SuitAir ${SUIT:-5} $C"; $B "server|VitalsSet Air 100 $H"
for i in $(seq 1 40); do sleep 1; tail -n +$M $LOG | grep -aq "BLACKED OUT" && break; done
tail -n +$M $LOG | grep -a "BLACKED OUT\|SuitAir\|tank empty\|suit tank" | grep -av "Bridge\|Cmd:" | cut -c12-24,40-200 | head -4
J=$(mark); py "d.key('client','SpaceBar',0.5); d.key('client','LeftShift',0.5)"; sleep 1.5
echo "jet lines while limp: $(tail -n +$J $LOG | grep -ac 'puff\|Jets\] .*fire\|jet burst')"; vit | cut -c1-150
py "r=[a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.EvaTetherReel) if a.get_actor_label()=='EVA_Reel_1'][0]; l=r.get_actor_location(); d.teleport('server', l.x + 50, l.y - 130, 90)"; sleep 1; $B "server|VitalsSet Air 100 $H"
K=$(mark); for i in 1 2 3; do py "f6.aim('server','EVA_Reel_1','Crank')"; sleep 0.3; rend Server; m=$(mark); py "f5.press('server','E',${CRANK:-14}.0,0.0)"; sleep 1; tail -n +$m $LOG | grep -aq "Use begin.*EvaTetherReel" && break; py "d.key('server','E',0.05)"; sleep 0.5; done; sleep ${CRANK:-14}
tail -n +$K $LOG | grep -a "Use begin.*EvaTetherReel\|clock stopped\|clock running" | grep -av Bridge | cut -c12-24,40-200 | head -4; m=$(mark); $B "client|EvaStatus"; sleep 0.6; tail -n +$m $LOG | grep -a "ThePower-$( echo $C | cut -d- -f2)" | cut -c60-220 | head -1
vit | cut -c1-150; tail -n +$K $LOG | grep -a "woke\|Inside\|reeled\|back inside\|OutsideTethered ->" | grep -av Bridge | cut -c12-24,40-200 | head -5
cap2 v2t_cranked >/dev/null
W=$(mark); $B "server|EvaCycle close force"; sleep 5; tail -n +$W $LOG | grep -a "woke up\|woozy\." | grep -av Bridge | cut -c12-24,40-200 | head -3
