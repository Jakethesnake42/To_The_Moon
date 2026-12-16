#!/bin/bash
# F2 tests 2+3 with lag: hard left bank (C-01 slides), the client stands on the hold floor during the bank, then walks uphill
# (+X) and downhill (-X) while it is still banked. p.NetShowCorrections 1 on the client. f2_walk.sh <tag>. Run in Cruise.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
TAG=${1:-walk100}
M=$(mark); echo "MARK $M"
$B "@py|$P; d.stop(); d.teleport('server',-150,-560,-90); d.teleport('client',60,-1050,180)"; sleep 1.5
$B "client|p.NetShowCorrections 1"; sleep 0.3
$B "@py|$P; d.look_at('server','C-01',keep=True)"; sleep 0.3
$B "@py|$P; f2.sample(24,0.25,'$TAG')"; sleep 1
W0=$(mark)
$B "server|NavInput 0 -1 -1"; sleep 3.6
$B "server|NavStatus"; sleep 0.1
cap2 ${TAG}_mid
W1=$(mark)
$B "@py|$P; d.walk('client',120,-1050,look='forward',speed=0.5,timeout=4)"; sleep 0.5
$B "server|NavInput off"; sleep 2.5
W2=$(mark)
$B "@py|$P; d.walk('client',-130,-1050,look='forward',speed=0.5,timeout=4)"; sleep 4
W3=$(mark)
waitlog $M "calm again" 30
sleep 2; $B "server|NavAuto on" "client|p.NetShowCorrections 0"
waitlog $M "SUMMARY $TAG" 40; sleep 0.5
since $M "\[Nav\]\|Ship\] Felt\|KickAll\|SUMMARY\|  C-\|  CART\|  player\|  frame\|walk \(ARR\|TIME\)\|refused\|Nav Flight\|  Felt" | grep -v "Bridge\]" | cut -c30-330
echo "CORR total $(corr $M) | standing-in-bank $(tail -n +$W0 $LOG | head -n $((W1-W0)) | grep -a -c 'Error for') | uphill $(tail -n +$W1 $LOG | head -n $((W2-W1)) | grep -a -c 'Error for') | downhill $(tail -n +$W2 $LOG | head -n $((W3-W2)) | grep -a -c 'Error for')"
tail -n +$M $LOG | grep -a 'Error for' | cut -c1-260 | head -8
