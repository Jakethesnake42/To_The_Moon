#!/bin/bash
# F5 test 11: the popped tie-down plate turning solid with players on and beside it (server-decided bRailSolid).
# Client stands on L1, host right beside it; pop; client walks off, host walks across it. Counts corrections.
cd $(dirname $0); source f5_lib.sh
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 1.5
$B "server|CargoToHold All"; sleep 1.5
py "p.place('C-01', 120, -950)"; sleep 0.5
py "d.teleport('client', -80, -650, 0); d.teleport('server', -80, -580, -90)"; sleep 1.5
$B "client|p.NetShowCorrections 1"
N=$(mark)
$B "server|ShipHit CargoHold"; sleep 1.5
py "f5.sample(('client','server'), 6.0, 0.1, 'rail')"
py "d.walk('client', 40, -650)"; sleep 2.0
py "d.walk('server', -80, -760)"; sleep 3.0
py "d.walk('server', -80, -560)"; sleep 3.0
echo "corrections since pop: $(corr $N)"
tail -n +$N $LOG | grep -a "tie-down\|Error for" | cut -c30-230
