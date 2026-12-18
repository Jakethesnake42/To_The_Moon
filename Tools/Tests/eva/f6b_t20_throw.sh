#!/bin/bash
# F6b round 5 test 20 (one AUTO Cruise): Throw (RMB) outside. WHO (default client, then server with WHO=server) floats
# clear of the rails with TOOL (default Mallet; on its 60 cm lanyard the cord eats most of a throw at once, so use
# TOOL=HullPlate, no lanyard, to read the throw itself; a thrown plate is lost and fined, then back on its rack) and: a tap (0.1 s: a gentle let-go, about the walker's speed
# + 30 cm/s), a 0.5 s hold (about 220 cm/s), a 1.0 s hold (about 400 cm/s). The tool's speed is tracked on the server
# every frame from the press to 0.6 s after the release (before the cord catches it). Shots: f6b5_throw_hint_<who> (the strip
# "[RMB] let go / hold to throw") and f6b5_throw_meter_<who> (a 2.5 s hold: "THROW #####").
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
W=${WHO:-client}; TL=${TOOL:-Mallet}
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
py "import usetrace as u; u.put_still('client',-520,-1300,300); u.put_still('server',-420,-1000,560)"; sleep 0.6
LOOK="d.look_at('client',(-1200,-1300,300),keep=True); d.look_at('server',(-1100,-1000,560),keep=True)"
give() { $B "$W|RepairGive $TL"; sleep 1.2; py "$LOOK; f6b._th = f6b.held('$W')"; sleep 0.6; }
# the thrown actor (the one in hand at give), its speed and distance from the walker, held or not
TH="'%s v %.0f d-pawn %.0f held %s' % (f6b._th.get_name(), f6b._th.get_velocity().length(), f6b.dist(f6b._th.get_actor_location(), d.server_pawn('$W').get_actor_location()), f6b.held('$W') == f6b._th)"
rel() { # rel <tag> <hold seconds>: the track starts with the press and runs 0.6 s past the release
  echo "$1 $(mark)"; py "f6b.track(lambda: $TH + ' | walker v %.0f' % d.server_pawn('$W').get_velocity().length(), $2 + 0.6, 0.0, '$1'); d.key('$W','RightMouseButton',$2)"
  sleep $2; sleep 2.6; }
give; echo "HINT $(mark)"; capl f6b5_throw_hint_$W
rel TAP 0.1
give; rel HOLD05 0.5
give; rel HOLD10 1.0
give; echo "METER $(mark)"; py "d.key('$W','RightMouseButton',2.5)"; sleep 1.3; capl f6b5_throw_meter_$W; sleep 1.5
py "d._lookers.clear()"
since $M "\[Grab\] .*\(let go\|threw\|dropped\)\|^HINT\|^METER" | grep -v "Bridge\]" | cut -c30-260
for t in TAP HOLD05 HOLD10; do echo "$t: $(since $M "TRK $t " | head -1 | cut -c50-260)"; echo "   after release: $(since $M "TRK $t " | grep "held False" | head -12 | grep -o ' v [0-9]* held' | awk '{print $2}' | tr '\n' ' ')"; echo "   max: $(since $M "TRK $t " | grep -o ' v [0-9]* held' | awk '{print $2}' | sort -n | tail -1) cm/s over $(since $M "TRK $t " | wc -l) samples"; done
