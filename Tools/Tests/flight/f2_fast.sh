#!/bin/bash
# F2 review fix 4: AUTO off, full throttle for ~13 s (~200 m/s), then NavInput off + NavAuto on. Expect the speed to
# ease back with no "[Nav] Felt motion on" after AUTO on and the cart/crates still. f2_fast.sh <tag>. Run in Cruise.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
TAG=${1:-fast0}
M=$(mark); echo "MARK $M"
$B "@py|$P; d.stop(); d.teleport('server',-150,-1250,-90); d.teleport('client',150,-600,-90)"; sleep 1
$B "@py|$P; f2.sample(30,0.5,'$TAG')"; sleep 0.5
$B "server|NavAuto off"; sleep 0.3
$B "server|NavInput 0 0 0 1"; sleep 13
$B "server|NavStatus"; sleep 0.3
A=$(mark)
$B "server|NavInput off"; $B "server|NavAuto on"; sleep 4; $B "server|NavStatus"; sleep 4; $B "server|NavStatus"; sleep 4; $B "server|NavStatus"
waitlog $M "SUMMARY $TAG" 30; sleep 0.5
since $M "\[Nav\]\|KickAll\|Nav Flight\|  Felt\|cruise sway" | grep -v "Bridge\]" | cut -c30-260
echo "after AUTO on: felt-on $(tail -n +$A $LOG | grep -a -c 'Felt motion on') kicks $(tail -n +$A $LOG | grep -a -c 'KickAllLoose')"
summ $TAG
python f2_smp.py $LOG $M $TAG | awk 'NR%2==1' | grep -o "^ *[0-9.]*\|CA([^ ]*\|1([^ ]*" | paste - - - | tail -22
