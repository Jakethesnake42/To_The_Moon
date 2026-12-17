#!/bin/bash
# F5 test 12 (Lvl_CargoRun): (a) client stands 3 m from CabinPort with no input when it holes: drift sampled (server and
# client copies), corrections counted; cork; Jump pops free. (b) A dropped wrench near the open hole goes out: lost, 50.
cd $(dirname $0); source f5_lib.sh
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2
$B "client|p.NetShowCorrections 1"
py "d.teleport('server', 100, -300, -90); d.teleport('client', 113, -1100, 180)"; sleep 1.5
N=$(mark)
py "f5.sample(('client',), 6.0, 0.1, 'drift')"; $B "server|ShipDamage CabinPort Holed"; sleep 6.5
echo "corrections during drift: $(corr $N)"
[ -n "$CAP" ] && cap5 ${CAP}_corked
py "d.key('client','SpaceBar',0.2)"; sleep 1.8
py "d.walk('client', 113, -1100)"; sleep 2.5        # walking away: free
py "f5.snap('walked away')"; sleep 0.3
# (b) wrench out of the hole
$B "server|ShipDamage CabinPort Intact"; sleep 0.5
py "d.teleport('client', -60, -1100, 180)"; sleep 1
$B "client|RepairGive Wrench"; sleep 0.8
py "d.set_view('client', 20, 180)"; sleep 0.3
$B "server|ShipDamage CabinPort Holed"; sleep 0.1
py "f5.grab('client')"; sleep 0.3                # let go of the wrench right at the hole
py "d.walk('client', 150, -1100)"; sleep 4
rs | grep -i "Wrench"
$B "server|PayoutStatus"; sleep 0.5
tail -n +$M $LOG | grep -a "\[Leak\]\|lost\|Lost\|Wrench" | grep -v "Bridge\]\|back on its hook\|Cmd:" | cut -c30-230
