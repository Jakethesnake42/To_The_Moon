#!/bin/bash
# F5 test 10 (Lvl_CargoRun): C-01 strapped on L1; ShipHit CargoHold pops the rail: crate hops loose (z watched on both
# machines), strap refused; bolt refused with the crate on it; crate moved off, client bolts it (3 s), strap again.
cd $(dirname $0); source f5_lib.sh
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 1.5
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 2.5
py "d.teleport('server', 60, -850, 90); d.teleport('client', 60, -560, 90)"; sleep 1
py "p.place('C-01', -145, -650)"; sleep 1.5
py "p.go('client', 'PF_TieDown_L1')"; sleep 1
py "p.use('client', 'PF_TieDown_L1', ${STRAP:-1.9})"; sleep 2.5
py "p.compare(('C-01',), 'before pop')"; sleep 0.3
N=$(mark)
py "f5.watch_crate('C-01', 1.0)"; $B "server|ShipHit CargoHold"; sleep 0.25
py "p.compare(('C-01',), 'pop+0.25')"; sleep 0.25
py "p.compare(('C-01',), 'pop+0.5')"; sleep 0.5
[ -n "$CAP" ] && cap5 ${CAP}_popped
py "p.compare(('C-01',), 'pop+1.5')"; sleep 0.5
py "p.use('client', 'PF_TieDown_L1', ${STRAP:-1.9})"; sleep 2.5        # strap refused (popped)
$B "client|RepairGive Wrench"; sleep 0.8
py "p.place('C-01', -118, -650)"; sleep 1.5                           # crate partly onto the popped rail
py "p.go('client', 'PF_TieDown_L1')"; sleep 1
py "p.use('client', 'PF_TieDown_L1', 3.5)"; sleep 4                   # bolt refused with the crate on it
py "p.place('C-01', -145, -480)"; sleep 1.5
py "p.go('client', 'PF_TieDown_L1')"; sleep 1
[ -n "$CAP" ] && cap5 ${CAP}_before_bolt
py "p.use('client', 'PF_TieDown_L1', 3.5)"; sleep 4.2
[ -n "$CAP" ] && cap5 ${CAP}_bolted
$B "client|RepairGive Tape"; sleep 0.5
py "p.place('C-01', -145, -650)"; sleep 1.5
py "p.go('client', 'PF_TieDown_L1')"; sleep 1
py "p.use('client', 'PF_TieDown_L1', ${STRAP:-1.9})"; sleep 2.5
tail -n +$M $LOG | grep -a "strapped\|tie-down\|Rail\|rail\|refused\|COMPARE\|C-01 gap\|HOP\|Use complete\|Error for" | grep -v "Bridge\]" | cut -c30-250
