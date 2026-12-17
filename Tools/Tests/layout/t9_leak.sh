#!/bin/bash
# physics-netcode: no hold leak while vented. Manual Cruise, a loose crate (C-03) in the hold mid-way.
# L1 hold pressurised: ShipDamage Hold Holed -> "[Leak] CargoHold holed", the crate pulled toward the hole; Intact.
# L2 vented (EvaCycle open force): Holed -> no leak suction, crate stays; then CYCLE back (pressurised) with the hole still
# open -> the leak starts; Intact.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lmanual
loadlt
M=$(mark); echo "MARK $M"
$B "server|EvaSuit" "client|EvaSuit"; sleep 1
py "d.teleport('server',60,-1720,-90); d.teleport('client',-60,-1800,-90)"; sleep 1
py "f5.put('C-03',0,-1000,60)"; sleep 3; py "lt.track('L1 before')"
echo "L1 $(mark)"; $B "server|ShipDamage Hold Holed"; sleep 4; py "lt.track('L1 holed 4s')"; capl t9_leak_pressurised
$B "server|ShipDamage Hold Intact"; sleep 4
py "f5.put('C-03',0,-1000,60)"; sleep 3
echo "L2 $(mark)"; $B "server|EvaCycle open force"; sleep 3; py "lt.track('L2 vented before')"
$B "server|ShipDamage Hold Holed"; sleep 4; py "lt.track('L2 vented holed 4s')"; capl t9_leak_vented
echo "L3 $(mark)"; $B "server|EvaCycle close force"; sleep 4; py "lt.track('L3 repressurised holed 4s')"
$B "server|ShipDamage Hold Intact"; sleep 2
since $M "Leak\]\|LogShipAirLeak\|LT\] TRACK\|LT\].*C-03\|Draft\|EvaCycle:\|^L[123]" | grep -v "Bridge" | cut -c30-260 | head -50
echo "CORR $(corr $M)"
