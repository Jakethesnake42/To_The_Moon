#!/bin/bash
# Stage 9 test 5 (Docs/PassengerExtras_Plan.md section 6, "the faulty interlock"): a fresh run in Cruise, the inner door
# left open, P-02 and P-03 unbelted, the host holding BO_Handle_Rib200_S. The client pulls the lever for real (2.4 s) from
# 1.2 m back with stat SoundWaves on both viewports: the urgent alarm, the INTERLOCK tile blinking Open / Off (WATCH lamp
# changes), then the stage 11 burst with the inner door open (cause Interlock): the cabin is pulled, the host on the handle
# stays. Shots s9_ilk_hold (1.2 s into the hold) and s9_ilk_fired. Then 35 s to show there is no auto cycle-in.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_lib.sh
T=${LAGTAG:-}
M=$(mark); echo "MARK $M"
[ "${FRESH:-1}" = "1" ] && bcruise >/dev/null
$B "server|PaxUnbelt P-02" "server|PaxUnbelt P-03"; sleep 1
py "d._lookers.clear(); s11.at('server','BO_Handle_Rib200_S',55)"; sleep 1.2; py "s11.hold('server','BO_Handle_Rib200_S',14)"; sleep 1
py "d.teleport('client', 110, -1745, 90)"; sleep 1; py "d.look_at('client', (86,-1647,282), True)"; sleep 0.8
$B "client|stat SoundWaves" "server|stat SoundWaves"; sleep 0.5
L=$(mark); py "f5.press('client','E',${PULL:-2.4},0.25); s9.watch(5.0, 0.1, 'ILK$T')"
sleep 1.45; cap9 s9${T}_ilk_hold
waitlog $L "Express Disembarkation lever by" 6 >/dev/null; sleep 0.4
cap9 s9${T}_ilk_fired
sleep 4; $B "client|stat SoundWaves" "server|stat SoundWaves"
$B "server|AirlockStatus" "server|OutsideStatus"; sleep 1
sleep ${AFTER:-35}; $B "server|AirlockStatus"; sleep 1
tail -n +$M $LOG | grep -a "\[S9\] WATCH\|\[Lever\]\|Express\|Interlock\|INTERLOCK\|\[PA\]\|\[Pull\]\|\[Blowout\]\|Fee recorded\|auto cycle\|ADRIFT\|adrift\|EvaLeverStatus\|OutsideStatus: \(Blowout\|ThePower\)" | grep -av "Bridge\]\|OutsideStatus: Roll" | cut -c40-330
