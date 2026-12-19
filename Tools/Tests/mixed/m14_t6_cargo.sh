#!/bin/bash
# Stage 14a test 6 + physics-netcode checks d (2P PIE, Lvl_CargoRun): run after `FINISH=0 dock/f7_a_manual.sh` has
# latched (Cargo Unload). Unload all, sign, wait 12 s at Refuel with the delivered crates hidden (probe both machines),
# refuel, depart, NET; then CONTINUE (NextRun): the crates come back at their placed spots (sleepwatch, state), the
# client pushes one, then grabs and carries C-01. Shots m14_t6_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh >/dev/null
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh
M=$(mark); echo "MARK $M"
P="import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/arrival'); import importlib, pf_driver as p, cargo_driver as d, ar, m14probe; importlib.reload(m14probe)"
st() { $B "@py|$P; m14probe.state('$1', ['C-'])" >/dev/null; sleep 1.5; tail -n +$M $LOG | grep -a "STATE $1 " | sed -E 's/rem=None //g' | cut -c48-330; }
grab() { $B "@py|$P; ar.approach('$1','$2',$3)"; sleep 0.5; $B "@py|$P; d.look_at('$1','$2',keep=True)"; sleep 0.5; $B "@py|$P; d.key('$1','LeftMouseButton')"; sleep 0.8; $B "@py|$P; d._lookers.pop('$1',None)"; }

$B "@py|$P; d.teleport('server', 60, -1380, -90); d.teleport('client', -60, -1300, -90)"; sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"
waitlog $M "Depot crew took" 15 >/dev/null; echo "REFUEL $(mark)"
tail -n +$M $LOG | grep -aE "Depot crew took|Phase 8/9|Phase 8/" | cut -c40-200
st "d refuel+1s"
$B "@py|$P; d.teleport('client', -60, -1700, 90)"; sleep 1.5; cap14 m14_t6_refuel_hidden
sleep 10; st "d refuel+12s"
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
$B "server|PayoutStatus"; sleep 2
tail -n +$M $LOG | grep -aE "Run summary built|Fee recorded" | cut -c40-260
stmt server; stmt client; cap14 m14_t6_cargo_statement
# CONTINUE: the next run brings the crates back
M2=$(mark)
$B "server|NextRun" "@py|$P; m14probe.sleepwatch(('C-',), 5.0, 'd continue')"; sleep 6.5
tail -n +$M2 $LOG | grep -aE "Mission started|Next run|SLEEPWATCH d continue C" | cut -c40-220
st "d continue+6s"
$B "@py|$P; d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -1700, 90)"; sleep 1.5; cap14 m14_t6_continue_back
# the client grabs C-01 (Small) and carries it 2 m, then drops it
M3=$(mark)
grab client C-01 110; sleep 1
$B "@py|$P; d.walk('client', 0, 0, look=None, speed=0.6, timeout=2.5, backwards=True)"; sleep 3
tail -n +$M3 $LOG | grep -aiE "grab|pick|held|carry" | grep -av "Bridge\]" | cut -c40-200 | head -6
$B "@py|$P; m14probe.state('d carried', ['C-01'])"; sleep 1.5; tail -n +$M3 $LOG | grep -a "STATE d carried" | cut -c48-330
cap14 m14_t6_client_carry
$B "@py|$P; d.key('client','LeftMouseButton')"; sleep 0.5
$B "@py|$P; m14probe.sleepwatch(('C-01',), 5.0, 'd dropped')"; sleep 6
tail -n +$M3 $LOG | grep -aE "SLEEPWATCH d dropped C|snapp" | cut -c40-220
$B "@py|$P; m14probe.state('d dropped', ['C-01'])"; sleep 1.5; tail -n +$M3 $LOG | grep -a "STATE d dropped" | cut -c48-330
echo "DONE $(mark)"
