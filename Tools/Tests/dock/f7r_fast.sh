#!/bin/bash
# F7 retest: a manual fast arrival. Nobody in the pilot seat; AUTO off and NavInput 0 0 0 $THR held from the cruise's
# last 10 s through the gate. Expect the berth re-plan line only if the arrival speed needs it, and TOO FAST possible.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); M0=$M; echo "MARK $M THR=${THR:-1.0}"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
sleep 34; $B "server|NavAuto off"; sleep 0.3; $B "server|NavInput 0 0 0 ${THR:-1.0}"
toarrive $M 60; echo "ARRIVE $(mark)"
py "f7.track(60, 1.0, ('server',), 'FA')"
waitlog $M "Gate crossed\|missed the gate\|approach control" 90; sleep 1
$B "server|NavInput off"
since $M0 "\[Dock\]\|re-plan\|moved out\|Flight -> Docking\|speed" | grep -a "Dock\]\|Nav\]" | grep -av "F7T" | cut -c30-300 | head -20
since $M0 "F7T. FA" | awk 'NR%3==1' | cut -c50-220 | head -25
