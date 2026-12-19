#!/bin/bash
# Stage 14a, physics-netcode check e (2P PIE, Lvl_CargoRun): the client holds C-01 on the delivery pad when the
# delivery is signed, so the depot crew takes it out of their hands at Refuel. Their hands should empty cleanly.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh >/dev/null
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh
M=$(mark); echo "MARK $M"
P="import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/arrival'); import importlib, pf_driver as p, cargo_driver as d, ar, m14probe; importlib.reload(m14probe)"
grab() { $B "@py|$P; ar.approach('$1','$2',$3)"; sleep 0.5; $B "@py|$P; d.look_at('$1','$2',keep=True)"; sleep 0.5; $B "@py|$P; d.key('$1','LeftMouseButton')"; sleep 0.8; $B "@py|$P; d._lookers.pop('$1',None)"; }
$B "server|EventBlowoutRoll off"; FIELD=off lcruise >/dev/null
waitlog $M "Phase 4/9: Cruise\|Phase .*: Cruise" 150 >/dev/null; echo "CRUISE"
$B "server|DockNow"; waitlog $M "Cargo Unload" 30 >/dev/null; echo "UNLOAD"; sleep 2
$B "server|CargoToZone All"; sleep 3
$B "@py|$P; d.teleport('server', 60, -1380, -90)"; sleep 0.5
grab client C-01 110; sleep 1.5
tail -n +$M $LOG | grep -a "\[Grab\]" | cut -c40-200 | tail -2
$B "@py|$P; m14probe.state('e held', ['C-01'])"; sleep 1.5; tail -n +$M $LOG | grep -a "STATE e held" | cut -c48-330
cap14 m14_e_held_on_pad
M2=$(mark)
$B "server|SignDelivery"; waitlog $M2 "Depot crew took [0-9]" 15 >/dev/null
$B "@py|$P; m14probe.sleepwatch(('C-01',), 3.0, 'e removed')"; sleep 1
cap14 m14_e_hands_empty; sleep 3
tail -n +$M2 $LOG | grep -aE "Delivered|delivered|Depot crew|\[Grab\]|Release|releas|correct|Correct|snapp|SLEEPWATCH e removed C" | grep -av "Bridge\]" | cut -c40-220 | head -20
$B "@py|$P; m14probe.state('e removed', ['C-01'])"; sleep 1.5; tail -n +$M2 $LOG | grep -a "STATE e removed" | cut -c48-330
echo "LINES after sign: $(( $(mark) - M2 ))"
tail -n +$M2 $LOG | grep -av "Bridge\]\|M14\]" | cut -c40-80 | sort | uniq -c | sort -rn | head -8
echo "DONE $(mark)"
