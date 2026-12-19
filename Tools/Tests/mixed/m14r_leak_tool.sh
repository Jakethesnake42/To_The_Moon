#!/bin/bash
# 14a fix retest B7 (2P PIE, Lvl_PassengerRun, Mixed run): a repair tool (EvaMalletTool) loose in the hold goes out of an
# air leak hole (ShipDamage Hold Holed, as layout/t9_leak.sh). The leak parks it outside, hidden and locked. On the
# client it should stay hidden, not simulate, still exist after 10 s; a late joiner the same; MissionStart puts it back.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh
TOOL=${TOOL:-EvaMalletTool}
M=$(mark); echo "MARK $M"
PQ="import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe)"
pr() { local m=$(mark); $B "@py|$PQ; $1" >/dev/null; sleep ${2:-2}; tail -n +$m $LOG | grep -a "\[M14\]" | cut -c48-330; }
$B "server|EventBlowoutRoll off" "server|NavField off"; sleep 0.3
$B "server|MissionStart ${RUN:-Mixed}"; sleep 2
$B "@py|import cargo_driver as d; d._lookers.clear(); d.teleport('server',60,-2100,-90); d.teleport('client', -95, -762, 180)"; sleep 1
$B "@py|import cargo_driver as d; d.look_at('client', (-174, -761, 131), True)"; sleep 1
$B "@py|import cargo_driver as d; d.key('client','LeftMouseButton',0.15)"; sleep 1.2; $B "@py|import cargo_driver as d; d._lookers.clear()"
$B "@py|import cargo_driver as d; d.walk('client', ${DX:-0}, ${DY:--1000}, look='forward', speed=0.8)"; sleep 5; $B "@py|import cargo_driver as d; d.key('client','LeftMouseButton',0.15)"; sleep 2
$B "@py|import cargo_driver as d; d.teleport('client', -60, -1800, -90)"; sleep 1
pr "m14probe.track_cls('B7L before', '$TOOL')"
$B "server|ReadyToLaunch"; sleep 2; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M "Cruise (untimed" 200 >/dev/null; echo "CRUISE"; $B "server|NavFuel 100"; sleep 1
pr "m14probe.track_cls('B7L cruise', '$TOOL')"
H=$(mark); $B "server|ShipDamage Hold Holed"; waitlog $H "$TOOL.*parked\|parked outside" 30 >/dev/null; sleep 2
tail -n +$H $LOG | grep -a "Leak\]\|$TOOL\|parked" | grep -av "Bridge\]\|M14\]" | cut -c30-230 | head -8
pr "m14probe.track_cls('B7L out', '$TOOL')"
$B "server|ShipDamage Hold Intact"; sleep 10
pr "m14probe.track_cls('B7L out+12s', '$TOOL'); m14probe.sweep('B7L', 'client')"
J=$(mark); $B "client|reconnect"; waitlog $J "Join succeeded" 30 >/dev/null; sleep 12; $B "@py|import cargo_driver as d; d.install()" >/dev/null
pr "m14probe.track_cls('B7L latejoin+12s', '$TOOL'); m14probe.sweep('B7L latejoin', 'client')"
sleep 10; pr "m14probe.track_cls('B7L latejoin+22s', '$TOOL')"
tail -n +$J $LOG | grep -aiE "$TOOL.*(clos|destroy)|static actor" | head -3
R=$(mark); $B "server|MissionStart ${RUN:-Mixed}"; sleep 4
pr "m14probe.track_cls('B7L reset', '$TOOL')"
tail -n +$R $LOG | grep -a "held still\|collision is back\|$TOOL" | cut -c30-230 | head -5
echo "DONE $(mark)"
