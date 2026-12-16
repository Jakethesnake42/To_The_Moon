#!/bin/bash
# F2 test 2 on the passenger run: hard bank with seated (belted P-02, unbelted P-01) and standing (P-03, P-04) passengers,
# bags and cups. f2_pax_bank.sh L|R <tag>. In Cruise after f2_pax_setup.sh.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
P="$P, px"
D=${1:-L}; TAG=${2:-paxbank$D}
if [ "$D" = "L" ]; then IN="0 -1 -1"; else IN="0 1 1"; fi
M=$(mark); echo "MARK $M"
py "d.stop(); d.teleport('server',-60,-560,-90); d.teleport('client',60,-560,-90)"; sleep 1
py "d.look_at('server',(0,-1000,120),keep=True); d.look_at('client',(0,-1000,120),keep=True)"; sleep 0.3
py "px.state('before $TAG')"; sleep 0.3
$B "@py|$P; f2.sample(26,0.5,'$TAG'); px.track(('P-01','P-02','P-03','P-04'),26,0.25,'$TAG')"; sleep 0.5
$B "server|NavInput $IN"; sleep 3.3
$B "server|NavStatus"; sleep 0.2
cap2 ${TAG}_mid
sleep 0.2
$B "server|NavInput off"; sleep 1.5
cap2 ${TAG}_after
waitlog $M "calm again" 40; sleep 3
$B "server|NavAuto on" "server|NavPilot off"
waitlog $M "TRACK $TAG done" 40; sleep 0.5
py "px.state('after $TAG')"; sleep 0.5
since $M "\[Nav\]\|Ship\] Felt\|KickAll\|sway\|Sway\|stumble\|\[Pax\]\|React\|thrown\|throw\|Nav Flight\|  Felt\|refused" | grep -v "Bridge\]" | cut -c30-300
summ $TAG
tail -n +$M $LOG | grep -a -A4 "TRACK $TAG done" | tail -4 | cut -c1-230
echo "CORR $(corr $M)"
