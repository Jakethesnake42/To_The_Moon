#!/bin/bash
# F5 test 22 (B2 retest): junction-box zap shove distance. usage: t22_zap.sh [client|server] [W=0|1]
# POSX/POSY: stand at (POSX or 60, POSY); the longest free in-ship lane is POSX=52 POSY=-445 (186 cm to the hold cart) instead of 100 cm in front of the box (the default spot is beside the aft bulkhead, whose doorframe at x -90 stops a -x shove after ~110 cm).
# Smacks the holed EngineBay box until it zaps (random), samples the zapped pawn 3 s at 0.1 s, prints the
# "[Move] ... carried" lines, corrections in the window and the sampled path. W=1: the zapped player holds W (toward the box) 0.3-1.6 s after the smack.
cd $(dirname $0); source f5_lib.sh
WHO=${1:-client}; HOLDW=${2:-0}
if [ "$WHO" = "client" ]; then OTHER=server; else OTHER=client; fi
$B "server|MissionStart Cargo"; sleep 2
for i in $(seq 1 12); do
  $B "server|ShipDamage EngineBay Holed"; sleep 0.5
  if [ -n "$POSY" ]; then py "d.teleport('$WHO', ${POSX:-60}, $POSY); d.teleport('$OTHER', -100, -1300)"; else py "f5.go('$WHO', 'EngineBay', 100); d.teleport('$OTHER', -100, -1300)"; fi; sleep 1.0
  py "f5.aim('$WHO', 'EngineBay')"; sleep 0.6
  N=$(mark); py "f5.sample(('$WHO',), 3.0, 0.1, 'zap$i')"; py "f5.hold_e('$WHO', 0.2)"
  if [ "$HOLDW" = "1" ]; then sleep 0.3; py "d.key('$WHO', 'W', 1.3)"; sleep 3.0; else sleep 3.3; fi
  if tail -n +$N $LOG | grep -aq "ZAP (shoved"; then
    echo "ZAP on try $i ($WHO, W=$HOLDW), corrections in window: $(corr $N)"
    tail -n +$N $LOG | grep -a "shove\|ZAP\|launched" | cut -c30-230
    tail -n +$N $LOG | grep -a "SAMPLE zap$i t=" | python -c "
import sys,re,math
L=[l for l in sys.stdin]
P=[tuple(int(v) for v in re.search(r'srv \((-?\d+), (-?\d+)',l).groups()) for l in L]
C=[tuple(int(v) for v in re.search(r'cli \((-?\d+), (-?\d+)',l).groups()) if 'cli (' in l else None for l in L]
g=[float(re.search(r'gap ([\d.]+)',l).group(1)) for l in L if 'gap' in l]
d=[math.hypot(p[0]-P[0][0],p[1]-P[0][1]) for p in P]
print('path: start %s end %s | max dist from start %.0f cm | max srv-cli gap %s' % (P[0],P[-1],max(d),('%.1f'%max(g)) if g else '-'))"
    exit 0
  fi
  $B "server|ShipDamage EngineBay Intact"; sleep 0.3
done
echo "no zap in 12 tries"
