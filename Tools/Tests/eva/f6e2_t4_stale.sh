#!/bin/bash
# F6e-2 follow-up (dd0f72c): Shift/Ctrl held from a rail go stale. For KEY = LeftControl then LeftShift: grab the door-arch
# rail (LMB 5 s) with KEY pressed at +0.5 s and held to +8.5 s; the rail lets go at 5 s. While KEY is still held: thrust
# readout and vertical speed (expect no D/U thrust, vz ~0). Then KEY released and pressed again for 1 s: thrust at once.
# AIRLOCK: walk out of the hold through the rear door with Ctrl held: the jets come live with Ctrl down, so no down-thrust.
# Run after f6e_go.sh (client outside, clipped). TAG = lag level. Shots f6e2_<TAG>_stale_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e2_lib.sh
loadf6e2
T=${TAG:-l0}; M=$(mark); echo "MARK $M"
$B "client|ttm.Eva.JetDebug 1" "client|EvaTether 30" "server|p.NetShowCorrections 1" "client|p.NetShowCorrections 1"
th() { st client | grep -a Client | grep -o 'jets [^|]*| hold [^|]*| thrust [^|]*| spool [^|]*| braced [a-z]* | move [a-z]* [^|]*' | head -1 | sed 's/ | hold [^|]*//'; }
vz() { py "v=d.pawn('client').get_velocity(); s=d.server_pawn('client').get_velocity(); f6e2.log('$T VZ $1: client v (%.1f, %.1f, %.1f) | server vz %.1f' % (v.x, v.y, v.z, s.z))"; sleep 0.3; grep -a "\[F6E2\] $T VZ $1:" $LOG | tail -1 | sed 's/.*VZ //'; }
for K in ${KEYS:-LeftControl LeftShift}; do
  echo "== $K from the rail"; $B "client|EvaJets 100"; $B "client|EvaHold off"; sleep 0.3
  py "import usetrace as u; u.put_still('client',-260,-460,0); d.look_at('client',(-233,-520,55),keep=True)"; sleep 1.2
  a=$(mark); py "d.key('client','LeftMouseButton',5.0)"; sleep 0.5; py "d.key('client','$K',8.0)"; sleep 1.0
  echo "  on the rail, $K held: $(th)"
  sleep 4.0   # the rail lets go at 5.0 s; $K still held to 8.5 s
  echo "  off the rail +0.5 s, $K held: $(th)"; echo "    $(vz off05)"
  sleep 0.7; cape f6e2_${T}_stale_${K}; echo "  +1.5 s: $(vz off15)"
  sleep 1.0; echo "  +2.5 s, $K held: $(th)"; echo "    $(vz off25)"
  sleep 1.2  # $K released at 8.5 s
  echo "  $K released: $(vz released)"; py "d.key('client','$K',1.0)"; sleep 0.8; echo "  $K pressed again +0.8 s: $(th)"; echo "    $(vz pressed08)"
  sleep 0.5; echo "  corrections $(cc $a) [$(ccl $a)]"
  $B "client|EvaHold on"; sleep 3; $B "client|EvaHold off"
done
if [ -z "$NOAIR" ]; then
  echo "== AIRLOCK exit with Ctrl held"; $B "client|EvaJets 100"; $B "client|EvaHold off"; sleep 0.3
  py "f6e.put('client', 0, -520, 133, 90, 0)"; sleep 1.5; echo "  inside: $(st client | grep -a Client | grep -o 'outside [A-Za-z]*.*move [a-z]*' | head -1 | cut -c1-120)"
  a=$(mark); py "d.key('client','LeftControl',6.0)"; sleep 0.3; py "d.key('client','W',2.5)"; sleep 3.0
  echo "  outside, Ctrl held: $(th)"; echo "    $(vz air1)"; sleep 1.0; echo "    $(vz air2)"; cape f6e2_${T}_stale_airlock
  sleep 2.0; echo "  Ctrl released: $(vz air_rel)"; py "d.key('client','LeftControl',1.0)"; sleep 0.8; echo "  Ctrl pressed again +0.8 s: $(th)"; echo "    $(vz air_press)"
  echo "  corrections $(cc $a) [$(ccl $a)]"
fi
echo "DONE $(mark)"
