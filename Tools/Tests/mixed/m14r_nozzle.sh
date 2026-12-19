#!/bin/bash
# 14a fix retest B1-B6 (2P PIE, either level): the depot nozzle and the home nozzle through a whole run.
# LAG=1 sets Net PktLag=100 / PktLoss=2 (again after every reconnect). RUN=Passenger|Cargo. TAG names the shots and lines.
#  B1 MissionStart at home: nozzles on both machines, again 10 s later; "held still" lines counted.
#  B2 late joiner at home and mid-flight: the same.
#  B3 dock at the depot (sleepwatch over the exterior switch), Refuel: the client grabs the depot nozzle, carries it,
#     drops it on the berth (sleepwatch), hose segment positions.
#  B4/B5 RefuelFill + Depart with the nozzle out, NextRun: holstered, hidden, not simulating on both.
#  B6 sweep for hidden simulating actors and actors below z -5000 on the client at home, in space, at the depot.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh >/dev/null
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests
T=${TAG:-x}; RUN=${RUN:-Passenger}
M0=$(mark); echo "MARK $M0 TAG $T RUN $RUN LAG ${LAG:-0}"
lag() { if [ "${LAG:-0}" = "1" ]; then bash $S/net_lag.sh 100 2; else bash $S/net_lag.sh 0 0; fi; }
P="import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe)"
pr() { local m=$(mark); $B "@py|$P; $1" >/dev/null; sleep ${2:-2}; tail -n +$m $LOG | grep -a "\[M14\]" | grep -av "SLEEPWATCH .*\[" | sed -E 's/rem=None //g' | cut -c48-330; }
st() { pr "m14probe.state('$T $1', ['DEPOT','NOZZLE']); m14probe.sweep('$T $1', 'client')"; }
held() { echo "HELD-STILL lines since $1: $(tail -n +$1 $LOG | grep -ac 'held still')"; tail -n +$1 $LOG | grep -a "held still\|collision is back" | cut -c30-230 | head -6; }
rejoin() { local m=$(mark); $B "client|reconnect"; waitlog $m "Join succeeded" 30 >/dev/null; sleep 1; lag; $B "@py|import cargo_driver as d; d.install()" >/dev/null; echo "REJOINED $(mark)"; }
lag
# B1
M=$(mark); $B "server|MissionStart $RUN"; sleep 4; st B1; sleep 10; st B1+10s; held $M
# B2 at home
M=$(mark); rejoin; sleep 14; st B2home+15s; sleep 10; st B2home+25s; held $M
# flight, B2 mid-flight
M=$(mark); $B "server|EventBlowoutRoll off"; FIELD=off RUN=$RUN lcruise >/dev/null; [ "$RUN" = "Passenger" ] && $B "server|PaxBelt All"
waitlog $M "Cruise (untimed" 150 >/dev/null; $B "server|NavFuel 100"; sleep 10; st B6space
rejoin; sleep 14; st B2flight+15s; sleep 10; st B2flight+25s; held $M
# B3 depot
M=$(mark); $B "server|DockNow"; waitlog $M "Exterior: Depot" 30 >/dev/null
$B "@py|$P; m14probe.sleepwatch(('DEPOT',), 6.0, '$T B3dock')"; sleep 7; tail -n +$M $LOG | grep -a "SLEEPWATCH $T B3dock D" | cut -c48-200
st B3depot
$B "server|MissionJump Refuel"; sleep 2
$B "@py|import cargo_driver as d; d._lookers.clear(); d.teleport('client', -280, 360, 90); d.teleport('server', -20, 180, 140)"; sleep 1.5
$B "@py|import cargo_driver as d; d.look_at('client', 'DEPOT_NOZZLE', keep=True)"; sleep 1
$B "@py|import cargo_driver as d; d.key('client','LeftMouseButton')"; sleep 1.2; $B "@py|import cargo_driver as d; d._lookers.pop('client', None)"
tail -n +$M $LOG | grep -a "\[Grab\].*DepotNozzle" | cut -c30-200 | tail -1
$B "@py|$P; m14probe.sleepwatch(('DEPOT',), 6.0, '$T B3carry'); d.walk('client', -200, 220, look=None, speed=0.5, timeout=3.0, backwards=True)"; sleep 7
tail -n +$M $LOG | grep -a "SLEEPWATCH $T B3carry D" | cut -c48-200
pr "m14probe.state('$T B3carried', ['DEPOT']); m14probe.hosepts('$T B3carried')"
$B "@py|import cargo_driver as d; d.key('client','LeftMouseButton')"; sleep 0.3
$B "@py|$P; m14probe.sleepwatch(('DEPOT',), 6.0, '$T B3drop')"; sleep 7; tail -n +$M $LOG | grep -a "SLEEPWATCH $T B3drop D" | cut -c48-200
pr "m14probe.state('$T B3dropped', ['DEPOT']); m14probe.hosepts('$T B3dropped'); m14probe.sweep('$T B6depot', 'client')"
$B "@py|import cargo_driver as d; d.look_at('server', (-240, 380, 50), True); d.teleport('client', 0, 520, 200)"; sleep 0.5; $B "@py|import cargo_driver as d; d.look_at('client', (-240, 380, 50), True)"; sleep 1.5
cap14 m14r_${T}_b3_dropped; $B "@py|import cargo_driver as d; d._lookers.clear()"
held $M
# B4/B5
M=$(mark); $B "server|RefuelFill 100"; sleep 2; $B "server|Depart"; sleep 5
tail -n +$M $LOG | grep -a "Depot nozzle .* holster\|Run summary built" | cut -c30-230
st B4payout
M=$(mark); $B "server|NextRun"; sleep 4; st B5home; sleep 10; st B5home+10s; held $M
echo "DONE $(mark)"
