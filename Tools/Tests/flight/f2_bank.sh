#!/bin/bash
# F2 test 2: hard bank. f2_bank.sh L|R <tag> [hold_s]. Run in Cruise after f2_setup_cargo.sh (or the passenger setup).
# Both players stand aft in the hold looking at C-01; the host holds NavInput 0 -+1 -+1 for hold_s, then off; sample 30 s,
# screenshots mid-bank, NavStatus at peak, wait for "calm again", then AUTO back on.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
D=${1:-L}; TAG=${2:-bank$D}; H=${3:-4}; LOOK=${LOOK:-C-01}
if [ "$D" = "L" ]; then IN="0 -1 -1"; else IN="0 1 1"; fi
M=$(mark); echo "MARK $M"
if [ -z "$NOPOS" ]; then
if [ "$D" = "L" ]; then SX=-150; else SX=150; fi
$B "@py|$P; d.stop(); d.teleport('server',$SX,-560,-90); d.teleport('client',$SX,-1150,90)"; sleep 1.5
fi
$B "@py|$P; d.look_at('server','$LOOK',keep=True); d.look_at('client','$LOOK',keep=True)"; sleep 0.5
$B "server|stat unit" "client|stat unit"; sleep 0.3
$B "@py|$P; f2.sample(${SAMPLE:-30},0.5,'$TAG')"; sleep 1
$B "server|NavInput $IN"; sleep 2.6
$B "server|NavStatus"; sleep 1.0
cap2 ${TAG}_mid
sleep $(python -c "print(max(0.2, $H-4.1))")
$B "server|NavInput off"; sleep 0.5
$B "server|NavStatus"; sleep 1
cap2 ${TAG}_after
waitlog $M "calm again" 40
sleep 3
$B "server|NavStatus" "@py|$P; d._lookers.clear()"; sleep 0.5
$B "server|NavAuto on" "server|stat unit" "client|stat unit"
waitlog $M "SUMMARY $TAG" 40
sleep 0.5
since $M "\[Nav\]\|Felt\|Ship\] Felt\|KickAll\|sway\|Pax\]\|Nav Flight\|SUMMARY\|  C-\|  CART\|  player\|  frame\|  cup\|refused\|Error for" | grep -v "Bridge\]" | cut -c30-330
echo "CORR $(corr $M)"
