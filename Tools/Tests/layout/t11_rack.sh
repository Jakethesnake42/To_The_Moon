#!/bin/bash
# HoldVolume bLuggageRack (ShipLayout_Plan section 18) on Lvl_PassengerRun, manual Cruise, lag on.
# Three bags racked (L-01, L-03, L-04 on the rack floor, inside PX_LuggageRack_Hold), L-02 on the hold floor.
# R1 LOOSE lamp on, CYCLE warning says 1 (client suited+clipped, host in the cabin, EvaCycle open with the rules).
# R2 door open: hard bank both ways, then a NavRock hit: racked bags stay, L-02 slides.  R3 CYCLE in.
# R4 hull hole in the hold (pressurised): L-02 pulled, racked bags not.  R5 L-01 lifted off the rack and dropped on the
# floor: CYCLE out warns 2.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || RUN=Passenger lmanual
loadlt; py "import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers'); import px"
PX="$P, px"
BT="b=px.bags(d.pc('server')); lt.log('BAGS %s ' + ' '.join('%s(%.0f,%.0f,%.0f)' % (k, v.get_actor_location().x, v.get_actor_location().y, v.get_actor_location().z) for k, v in sorted(b.items())))"
bt() { $B "@py|$PX; ${BT/\%s /$1 }"; sleep 0.4; }
M=$(mark); echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 1
$B "@py|$PX; px.bag_place('L-01',70,-850,75); px.bag_place('L-03',140,-850,75); px.bag_place('L-04',70,-950,75); px.bag_place('L-02',-60,-900,60)"; sleep 4
bt R0; py "lt.lamps('R0')"
echo "R1 cycle out $(mark)"
py "d.teleport('server',40,-1720,-90)"; sleep 0.5
py "d.teleport('client',0,-1480,-90)"; sleep 1; py "f6.use('client','EVA_Wheel_Room',3.8)"; sleep 5
$B "client|EvaSuit on"; sleep 1.5; py "d.teleport('client',-60,-480,90)"; sleep 1; py "f6.use('client','EVA_DRing_1',3.5)"; sleep 4.5
py "d.teleport('client',-150,-520,90)"; sleep 1; py "f6.use('client','EVA_CyclePanel_Hold',0.3)"; sleep 2; capl t11_cycle_warning
waitlog $M "Outer hatch OPEN\|HATCH OPEN\|hatch open" 15; sleep 1; bt R1open; py "lt.lamps('R1 open')"
echo "R2 bank $(mark)"; py "d.teleport('client',0,-1300,90)"; sleep 0.5
$B "server|NavInput 0 1 0 0"; sleep 3; $B "server|NavInput 0 -1 0 0"; sleep 3; $B "server|NavInput 0 0 0 0"; sleep 3; bt R2bank
echo "R2 rock $(mark)"; $B "server|NavRock medium 0 0 3"; waitlog $M "HIT:" 12; sleep 3; bt R2rock; capl t11_after_rock
echo "R3 cycle in $(mark)"; py "d.teleport('server',40,-1720,90)"; sleep 0.8; py "f6.use('server','EVA_CyclePanel_Room',0.3)"; sleep 8; bt R3
echo "R4 hull hole $(mark)"; $B "@py|$PX; px.bag_place('L-02',-60,-900,60)"; sleep 3; bt R4before
$B "server|ShipDamage Hold Holed"; sleep 5; bt R4holed; $B "server|ShipDamage Hold Intact"; sleep 2
echo "R5 lifted off $(mark)"; $B "@py|$PX; px.bag_place('L-02',-60,-900,60); px.bag_place('L-01',-60,-1100,60)"; sleep 3; bt R5; py "lt.lamps('R5')"
py "d.teleport('client',-150,-520,90)"; sleep 1; py "f6.use('client','EVA_CyclePanel_Hold',0.3)"; sleep 3
since $M "CYCLE\|loose\|LAMPS R[0-9a-z ]* server\|BAGS\|HIT:\|Leak\]\|Lost overboard\|refused\|^R[0-9]" | grep -v "Bridge" | cut -c30-330 | head -60
echo "CORR $(corr $M)"
