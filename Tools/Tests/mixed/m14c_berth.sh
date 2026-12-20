#!/bin/bash
# Stage 14c fix retest (895f2e8): crate falls after a teleport count again, resets and guard rescues don't.
# 2P PIE in Lvl_PassengerRun, Mixed run. In Cruise: C-04 sent to the hold by CargoToHold (a reset), then placed under the
# floor (the loose-body guard puts it back): neither may log HARD IMPACT. Docked: C-03 placed 5 m over the
# berth: expect "lands at N cm/s T s after a teleport: a clean fall, it counts", HARD IMPACT, a dent, and a damaged
# receipt for Vandersnoot. Then CargoToDock C-04 (a reset at the dock). He walks to the DELIVERIES pad with both players in the
# cabin; after signing, the "+2 (enjoying the lounge)" lines must follow "Now, the lounge.". NODROP=1 skips the drop (a clean
# +10 receipt). Shots ${PREFIX:-fix_m14c}_berth_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14c; source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage12/s12_lib.sh >/dev/null 2>&1; loads12 >/dev/null 2>&1
PQ="import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe)"
q() { $B "@py|$PQ; $1" >/dev/null; sleep ${2:-0.6}; }
pz() { $B "@py|import cargo_driver as d, pf_driver as p, px, s12; $1" >/dev/null; sleep ${2:-0.8}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]" | cut -c12-24,30-260; }
R=${PREFIX:-fix_m14c}_berth
IMP="HARD IMPACT\|lands at\|dented\|Loose body guard\|CargoToHold\|CargoToDock\|clean fall"
M=$(mark); echo "MARK $M"
$B "server|EventBlowoutRoll off" "server|NavField off"; $B "server|MissionStart Mixed"; sleep 2
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1
q "d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -2000, -90)" 1
q "m14probe.place('C-03', 0, -1480, 40)"; q "m14probe.place('C-01', -80, -700, 40)"; q "m14probe.place('C-04', 80, -700, 40)" 3
$B "server|ReadyToLaunch"; sleep 2; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M "Cruise (untimed" 200 >/dev/null; echo "CRUISE"
X=$(mark); $B "server|CargoToHold C-04"; sleep 4; echo "-- reset (CargoToHold C-04 in flight):"; since $X "$IMP\|C-04" | head -6
# The guard only watches loose, simulating bodies it has seen inside (a strapped crate moved by the probe stays frozen):
# C-04 is loose after CargoToHold (in the aisle: move it aside so he can walk out), let it rest, then put it under the floor
q "m14probe.place('C-04', 100, -800, 40)" 3; G=$(mark); q "m14probe.place('C-04', 100, -800, -150)" 4
echo "-- guard rescue (C-04 under the floor):"; since $G "$IMP" | head -6
T=$(mark); $B "server|DockNow"; waitlog $T "Turnaround: the shore clock runs" 60 >/dev/null; echo "TURNAROUND"
pz "p.go('server','PF_DoorLatch')"; pz "p.use('server','PF_DoorLatch',1.8)" 2.6; pz "p.go('server','PF_DoorButton_Inside')"; pz "p.use('server','PF_DoorButton_Inside',0.2)" 4
# Both players in the cabin, out of the doorway, while he walks out to the DELIVERIES pad
q "d._lookers.clear(); d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -2000, -90)" 1
$B "server|SeatBeltSign off"; sleep 1; P=$(mark); $B "server|PaxUnbelt All"; waitlog $P "waits by the DELIVERIES pad" 20 >/dev/null; sleep 12
echo "-- pad walk:"; since $P "Vandersnoot.*pad\|Vandersnoot is stuck\|Vandersnoot.*lounge" | head -6
$B "@py|import px, cargo_driver as d; l=px.pax(d.pc('server'))['P-02'].get_actor_location(); unreal.log('[P02] pad wait at (%.0f, %.0f)' % (l.x, l.y))" >/dev/null; sleep 0.6; since $P "\[P02\] pad wait"
q "d.teleport('client', -150, -150, 90); d.look_at('client', (0, 250, 40), True)" 1
if [ -z "$NODROP" ]; then
  D=$(mark); q "m14probe.place('C-03', 0, 250, 500)" 4; echo "-- berth drop (C-03 from 5 m):"; since $D "$IMP\|C-03\|Careful" | head -8; cap14 ${R}_drop
fi
Z=$(mark); $B "server|CargoToDock C-04"; sleep 3; echo "-- reset (CargoToDock C-04 docked):"; since $Z "$IMP\|C-04" | head -5
$B "server|CargoToZone All"; sleep 3; S=$(mark); $B "server|SignDelivery"; sleep 4; echo "-- receipt:"; since $S "Receipt frozen\|on the receipt\|Vandersnoot: mood\|LOOK at it\|Splendid" | head -6
sleep 20; echo "-- after signing (lounge order):"; since $S "Vandersnoot.*lounge\|Vandersnoot: \"\|Vandersnoot is stuck" | head -10
$B "server|CrateStatus"; sleep 1; since $S "C-03" | grep -a "dent\|Damaged\|Intact" | head -2
echo "DONE $(mark)"
