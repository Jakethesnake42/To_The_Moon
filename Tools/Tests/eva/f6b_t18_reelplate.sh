#!/bin/bash
# F6b round 4 test 18 (one AUTO Cruise into Docking): the client floats outside holding a hull plate when the Docking
# reel-in starts. Expect: no "slipped (snagged)" drop, no lost plate or 100 fee, the plate ends up inside with them (in
# their hands, or "came in with" them). WHERE: the client's spot outside (zone, out, up, side; default CargoHold 150).
# Tracks the plate (server world) every TRKDT s from the reel-in; shot f6b4_reelplate_after once docked.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.5
py "f6b.stand('client',${WHERE:-'CargoHold',150,0,0})"; sleep 0.6
$B "client|RepairGive HullPlate"; sleep 1.2
py "h = f6b.held('client'); f6b._rp = h.get_name() if h else ''; f6b.log('REEL holds %s' % (h.get_name() if h else None))"
pl="' | '.join('%s %s held %s v %.0f' % (t.get_name(), f6b._v(t.get_actor_location()), t.is_held(), t.get_velocity().length()) for t in f6b.tools('HullPlate','server') if t.get_name() == f6b._rp)"
echo "WAIT $(mark)"; waitlog $M "Arrival: reeling in" 90 >/dev/null
py "f6b.track(lambda: $pl + ' || client ' + f6b._v(d.server_pawn('client').get_actor_location()), 25.0, ${TRKDT:-1.0}, 'REEL')"
waitlog $M "Docked at the depot" 60 >/dev/null; sleep 2.5
py "h = f6b.held('client'); f6b.log('REEL after docking: client holds %s at %s; plates %s' % (h.get_name() if h else None, f6b._v(d.server_pawn('client').get_actor_location()), $pl))"
capl f6b4_reelplate_after
$B "server|MissionStatus" "server|RepairStatus"; sleep 1
echo "snag lines: $(since $M 'slipped (snagged)' | wc -l) | lost lines: $(since $M 'drifted away\|Lost\|lost' | grep -v Bridge | wc -l)"
since $M "Arrival\|reeled\|Plate:\|Grab\] .*HullPlate\|snagged\|came in\|Docked at\|REEL holds\|REEL after\|[Ff]ee\|overboard\|Lost\|drifted" | grep -v "Bridge\]" | cut -c30-300
since $M "TRK REEL" | cut -c30-300
