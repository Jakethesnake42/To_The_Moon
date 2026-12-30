#!/bin/bash
# Pillbox M6 (editor-operator): seconds from the PA's field call to a seated gunner. <who> waits in the pilot seat
# (FROM=pilot) or in the hold (FROM=hold, at HX HY); at the PA line it leaves the seat (Space), walks to the hatch, looks
# at the cord and taps E (real Use) until it mans. Run in Cruise with a field coming (NavField on before the launch, or
# NavFieldNow). Usage: pb_m6.sh <who> <pilot|hold> [wait_s]
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/reward/r2c_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mission/s123_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/pb_lib.sh
W=$1; FROM=$2; WAIT=${3:-120}; HX=${HX:--130}; HY=${HY:--900}
r2py "d._lookers.clear(); d._movers.clear()"
if [ $FROM == pilot ]; then
  # p.go puts the pawn at (38,-2702), inside the console: with no free stand-up spot the seat returns you there, stuck
  r2py "import s5_body as s5, unreal; s5.body_on('server', s5._name('$W')).set_actor_location(unreal.Vector(-20,-2610,133), False, True)"; sleep 1; r2py "import pf_driver as p; p.aim('$W','FD_PilotSeat')"; sleep 0.8
  rendw $W; r2py "import pf_driver as p; p.use('$W','FD_PilotSeat')"; sleep 2
else
  r2py "import s5_body as s5, unreal; s5.body_on('server', s5._name('$W')).set_actor_location(unreal.Vector($HX,$HY,133), False, True)"; sleep 1
fi
M=$(mark); echo "M6 $W from $FROM: waiting for the PA field call"
for i in $(seq 1 $((WAIT*2))); do since $M "scenic asteroid area" | grep -q . && break; sleep 0.5; done
pa=$(tail -n +$M $LOG | grep -a "scenic asteroid area" | head -1 | cut -c2-24)
[ -z "$pa" ] && { echo "M6: no PA call in $WAIT s"; exit 1; }
echo "PA at $pa"
if [ $FROM == pilot ]; then for i in 1 2 3; do rendw $W; r2py "d.key('$W','SpaceBar',0.15)"; sleep 0.8; since $M "leaves FD_Pilot\|leaves .*PilotSeat" | grep -q . && break; done; fi
if [ $FROM == pilot ]; then LEGS="0:-1960:8"; else LEGS="${HX}:-1380:4 0:-1420:3 0:-1960:6"; fi   # round the hold crates and the seats
for leg in $LEGS; do IFS=: read x y t <<< "$leg"; r2py "d.walk('$W', $x, $y, look='forward', timeout=$t)"
  for i in $(seq 1 $((t*4))); do sleep 0.25; tail -n 3 $LOG | grep -aq "walk ARRIVED\|walk TIMEOUT" && break; done; done
r2py "d._movers.clear(); import pb_pie as pb; d.look_at('$W', tuple(pb.cord_point('server').to_tuple()))"
for i in 1 2 3 4 5 6; do rendw $W; r2py "d.key('$W','E',0.15)"; sleep 0.7; since $M "mans the Rock-Buster" | grep -q . && break; done
man=$(tail -n +$M $LOG | grep -a "mans the Rock-Buster" | head -1 | cut -c2-24)
first=$(tail -n +$M $LOG | grep -a "\[Field\] \(HIT\|Near miss\|Glanc\|Clean\)" | head -1 | cut -c2-24)
python - "$pa" "$man" "$first" "$FROM" <<'PY'
import sys, datetime
f = lambda s: datetime.datetime.strptime(s, '%Y.%m.%d-%H.%M.%S:%f') if s else None
pa, man, first, frm = f(sys.argv[1]), f(sys.argv[2]), f(sys.argv[3]), sys.argv[4]
print('M6 from %s: PA -> seated %s s; first crosser event %s s after the PA' % (frm, '%.1f' % (man - pa).total_seconds() if man else 'NOT SEATED', '%.1f' % (first - pa).total_seconds() if first else 'none yet'))
PY
tail -n +$M $LOG | grep -a "walk to\|leaves\|pulls the cord\|mans the\|refused\|\[Field\] \(HIT\|Near\)" | cut -c12-24,30-200 | head -12
