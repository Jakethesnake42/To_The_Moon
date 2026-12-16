#!/bin/bash
# Client bumps through standing passengers in the aisle N times. Usage: px_bump.sh <ids...>
cd $(dirname $0); source px_lib.sh
for id in "$@"; do $B "server|PaxStand $id"; sleep 0.3; done
sleep 1.5
py "d.teleport('client',0,-800,-90)"; sleep 1.5
M=$(mark)
for i in 1 2 3; do
  py "d.walk('client',5,-1300,look='forward')"; sleep 3.2
  py "d.walk('client',-5,-800,look='forward')"; sleep 3.2
done
py "px.state('after bumps')"; sleep 1
echo "BUMP mark $M"
since $M "client walk\|trusted\|Error for\|\[Pax\]\|stumbl" | sed 's/ meshrot.*//' | cut -c1-200
echo CORR $(corr $M); echo TRUSTED $(since $M "trusted client position" | wc -l)
