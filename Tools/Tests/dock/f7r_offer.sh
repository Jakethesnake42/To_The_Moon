#!/bin/bash
# 560c91f regression: a normal run (fuel left), the client standing at the docking station without manning it. From the
# turnaround on the station offers "Take the docking controls" (shots at the turnaround and the back-in start, DockStatus
# on both machines); then the client takes it (f7.man) and backs in with the keys (f7.fly) to a manual LATCHED.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); echo "MARK $M"; T=${TAG:-of}
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
py "d.teleport('client', 152, -1760, 90); d.look_at('client', (152,-1644,190), keep=True)"; sleep 1
toarrive $M 120; echo "ARRIVE $(mark)"; capl f7${T}_approach
waitlog $M "Phase Approach -> Turnaround" 90; sleep 2; ds client; ds server; capl f7${T}_turnaround
waitlog $M "Phase Turnaround -> BackIn" 60; sleep 1; ds client; capl f7${T}_backin
py "f7.man('client')"; sleep 3; ds client
py "f7.fly('client', far=1.0, near=0.4)"
waitlog $M "LATCHED" 150; echo "LATCHED $(mark)"; sleep 1; ds client; capl f7${T}_latched
dlog $M | grep -a "Control\|LATCHED\|Phase\|took\|mans" | grep -av "F7T. H \|fly: ph" | tail -20
echo "DONE $(mark)"
