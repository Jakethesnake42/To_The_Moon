#!/bin/bash
# 14a fix retest B7 (2P PIE, Lvl_CargoRun): a repair tool (EvaMalletTool, off the EVA tool board) loose in the hold goes out
# with the Express Disembarkation lever (the client takes it off the EVA tool board and drops it on the hold floor) (the stage 9 lever setup of s9_t3_mixed.sh). The airlock parks a generic prop
# outside, hidden and locked. On the client it should stay hidden, not simulate, still exist after 10 s, and a late joiner
# should see it the same. Shots m14r_b7_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh
TOOL=${TOOL:-EvaMalletTool}   # a class with one instance (names differ between the PIE worlds)
M=$(mark); echo "MARK $M"
PQ="import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe)"   # not P: py() from the s8/s9 libs uses $P
pr() { local m=$(mark); $B "@py|$PQ; $1" >/dev/null; sleep ${2:-2}; tail -n +$m $LOG | grep -a "\[M14\]" | cut -c48-330; }
$B "server|EventBlowoutRoll off" "server|NavField off"; sleep 0.3
$B "server|MissionStart ${RUN:-Cargo}"; sleep 2
py "d.teleport('server',60,-2100,-90); d.teleport('client',-60,-1000,90)"; sleep 1
# the Cargo Cruise leg is 45 s, so the tool goes on the hold floor in Boarding
py "d._lookers.clear(); d.teleport('client', -95, -762, 180)"; sleep 1; py "d.look_at('client', (-174, -761, 131), True)"; sleep 1
py "d.key('client','LeftMouseButton',0.15)"; sleep 1.2; py "d._lookers.clear()"
tail -n +$M $LOG | grep -a "\[Grab\].*$TOOL" | cut -c30-200 | tail -1
py "d.walk('client', -60, -620, look='forward', speed=0.8)"; sleep 4; py "d.key('client','LeftMouseButton',0.15)"; sleep 2
pr "m14probe.track_cls('B7 before', '$TOOL')"
$B "server|CargoToHold C-01"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 2
$B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M "Cruise (untimed" 200 >/dev/null; echo "CRUISE"; $B "server|NavFuel 100"; sleep 1
py "d.teleport('client', 0, -1730, 90)"; sleep 0.6; py "p.use('client','EVA_Wheel_Hold', 2.4)"; sleep 3.4
py "d.teleport('client', -90, -1900, 60)"; sleep 0.4
py "d._lookers.clear(); d.teleport('server', 110, -1745, 90)"; sleep 1; py "d.look_at('server', (86,-1647,282), True)"; sleep 0.8
L=$(mark); py "f5.press('server','E',2.4,0.25)"; waitlog $L "Express Disembarkation lever by" 6 >/dev/null; echo "PULLED"
sleep 8; py "d._lookers.clear()"
tail -n +$L $LOG | grep -a "$TOOL\|parked outside\|Lost overboard\|lost overboard" | grep -av "Bridge\]\|M14\]" | cut -c30-230 | head -8
pr "m14probe.track_cls('B7 out', '$TOOL')"
sleep 10; pr "m14probe.track_cls('B7 out+10s', '$TOOL'); m14probe.sweep('B7', 'client')"
J=$(mark); $B "client|reconnect"; waitlog $J "Join succeeded" 30 >/dev/null; sleep 12; $B "@py|import cargo_driver as d; d.install()" >/dev/null
pr "m14probe.track_cls('B7 latejoin+12s', '$TOOL'); m14probe.sweep('B7 latejoin', 'client')"
sleep 10; pr "m14probe.track_cls('B7 latejoin+22s', '$TOOL')"
tail -n +$J $LOG | grep -aiE "$TOOL.*(clos|destroy)|static actor" | head -3
# the next MissionStart puts it back
R=$(mark); $B "server|MissionStart ${RUN:-Cargo}"; sleep 4
pr "m14probe.track_cls('B7 reset', '$TOOL')"
tail -n +$R $LOG | grep -a "held still\|collision is back" | cut -c30-230 | head -4
echo "DONE $(mark)"
