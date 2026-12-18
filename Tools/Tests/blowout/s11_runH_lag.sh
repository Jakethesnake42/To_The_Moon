#!/bin/bash
# Stage 11 lag run (Docs/PassengerExtras_Plan.md section 4 checks): LAG/LOSS on both sides (net_lag.sh), a fresh
# passenger run in AUTO Cruise; the host holds BO_Handle_Rib1400_P, the client stands free in the hold (Y -900).
# EventBlowout: the client is blown out. s11.mon every 0.1 s; s11_trackjump.py reports the client's own track (no snap)
# and the client-vs-server gap; the log must have no "safety net" line. Then the client puffs back in. Shots s11_<TAG>_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
TAG=${TAG:-H100}; LAG=${LAG:-100}; LOSS=${LOSS:-2}
[ "${SKIPGO:-0}" = "1" ] || bcruise
bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh $LAG $LOSS
M=$(mark); echo "MARK $M"
py "d.teleport('client',-40,-900,90); s11.at('server','BO_Handle_Rib1400_P',55)"; sleep 1.5
py "s11.hold('server','BO_Handle_Rib1400_P',9)"; sleep 1
py "d.look_at('server',(0,-400,150)); d._lookers.clear(); s11.mon(14,0.1,'$TAG')"
$B "server|EventBlowout"; sleep 3.4; cap11 s11_${TAG}_burst; sleep 2.0; cap11 s11_${TAG}_out; sleep 6
python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_trackjump.py "$(cygpath -w $LOG)" $M _C_0 _C_1
blog $M | grep -a "CDACE\|safety\|BURST\|Burst" | grep -v "ST \|OutsideStatus" | head -12
# puff back
py "d._lookers.clear(); s11.mon(12,0.1,'${TAG}p')"; M2=$(mark)
py "c=d.server_pawn('client').get_actor_location(); d.look_at('client',(0,-560,max(120,c.z+40)))"; sleep 0.4; py "d.key('client','SpaceBar',0.12)"; sleep 0.8; py "d.key('client','SpaceBar',0.12)"; sleep 9
python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_trackjump.py "$(cygpath -w $LOG)" $M2 _C_0 _C_1
blog $M2 | grep -a "CDACE\|safety\|back inside\|rescued" | grep -v "ST \|OutsideStatus" | head -8
bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh 0 0
