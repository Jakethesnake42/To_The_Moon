#!/bin/bash
# Stage 11 tests 3 and 4 (the inner door save): a fresh passenger run in AUTO Cruise, the seat belt sign off; P-01 and
# P-02 unbelted and standing in the cabin aisle (Y -1750 / -1850), P-03 standing in the hold (Y -900); the host on
# BO_Handle_Rib200_S. The client stands at the inner door's cabin-side wheel (its Use box is EVA_Wheel_Hold's, at Y -1643)
# and starts the 2 s wheel LEAD seconds after the warning starts (LEAD=0.3: sealed in time; LEAD=2.5: still turning at
# the burst, torn from the hands). Shots s11_<TAG>_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
TAG=${TAG:-B}; LEAD=${LEAD:-0.3}; HP=${HP:-P-03}
[ "${SKIPGO:-0}" = "1" ] || bcruise
M=$(mark); echo "MARK $M"
$B "server|SeatBeltSign off"; sleep 0.5; $B "server|PaxUnbelt P-01" "server|PaxUnbelt P-02" "server|PaxUnbelt $HP"; sleep 0.5
$B "server|PaxStand P-01" "server|PaxStand P-02" "server|PaxStand $HP"; sleep 2.5
py "px.place('P-01',-30,-1750,125,90); px.place('P-02',30,-1850,125,90); px.place('$HP',60,-900,125,90)"; sleep 0.5
py "d.teleport('client',0,-1720,90); s11.at('server','BO_Handle_Rib200_S',55)"; sleep 1.2
py "s11.hold('server','BO_Handle_Rib200_S',9)"; sleep 1
py "d.look_at('client',(0,-1643,140))"; sleep 0.2
$B "server|EventBlowout"; sleep $LEAD; py "f5.press('client','E',${HOLD:-2.4},0.0)"; echo "WHEEL $(mark)"; sleep 1.0; cap11 s11_${TAG}_wheel; sleep 2.5; cap11 s11_${TAG}_burst; sleep 4
$B "server|OutsideStatus"; sleep 1
blog $M | grep -v "ST \|OutsideStatus: \(Mrs\|Mr\.\|Bev\|Dr\.\|Roll\|ThePower\)" | head -50
tail -n +$M $LOG | grep -a "Wheel\|wheel\|seal\|Seal\|inner door\|Inner door" | grep -av "Bridge\]\|OutsideStatus" | cut -c30-260 | head -20
