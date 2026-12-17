#!/bin/bash
# F5 test 6: client tapes the Nose hole (3 s hold); flutter at 50 s, peel at 60 s; re-tape and a hit elsewhere peels it;
# tape again, then a plate seats over the tape and is welded (host holds, client welds): Patched.
cd $(dirname $0); source f5_lib.sh
Z=${Z:-Nose}; W=${W:-client}
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2
py "d.teleport('server', 120, -700, yaw=-90)"; sleep 0.3
py "f5.go('$W', '$Z', 120)"; sleep 1
$B "$W|RepairGive Tape"; sleep 0.8
py "f5.aim('$W', '$Z')"; sleep 0.3
$B "server|ShipDamage $Z Holed"; sleep 1.5
py "d.key('$W','SpaceBar',0.2)"; sleep 1.6    # wriggle free if corked
py "f5.aim('$W', '$Z')"; sleep 0.3
py "f5.hold_e('$W', 3.6)"; sleep 1.6
[ -n "$CAP" ] && cap5 ${CAP}_taping
sleep 3
[ -n "$CAP" ] && cap5 ${CAP}_taped
sleep ${WAIT1:-46}
[ -n "$CAP" ] && cap5 ${CAP}_flutter
sleep ${WAIT2:-11}
rlog $M | grep -i "tape\|cork\|pops" 
