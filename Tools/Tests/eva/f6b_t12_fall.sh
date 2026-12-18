#!/bin/bash
# F6b test 12 (one AUTO Cruise into Docking): a hull plate let go after Docking falls off the ship once and goes back on
# its rack (no endless fall, no spam). Docked at the depot, the client carries a plate out of the rear door to the end of
# the depot floor (EDGEY, default 620), is handed a plate there and lets go over the edge. (Let go outside during the Docking reel-in, a plate
# snags off and drifts away, lost, before the ship docks; teleporting a loose plate out of the hold trips the ship's
# loose body guard.) Counts "fell off the ship" / "fell away" lines; tracks the plates' z.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
echo "WAIT $(mark)"; waitlog $M "Docked at the depot" 90 >/dev/null; sleep 3.5
# docked: the client walks out of the rear door onto the depot floor (z 35, ends about y 600) in steps, faces the
# open end, takes a plate and lets go over the edge
# (a teleport with the plate in hand snags it off, so the client walks out empty-handed and is handed the plate there)
for y in -300 0 300 ${EDGEY:-620}; do py "import usetrace as u; u.put_still('client',0,$y,125); d.look_at('client',(0,1400,60),keep=True)"; sleep 0.6; done
$B "client|RepairGive HullPlate"; sleep 1.2
py "f6b.log('EDGE before drop ' + ' '.join('%s %s' % (t.get_name(), f6b._v(t.get_actor_location())) for t in f6b.tools('HullPlate','server')))"
echo "EDGE $(mark)"; py "d.key('client','LeftMouseButton',0.2)"; sleep 0.3
py "f6b.track(lambda: ' '.join('%s z %.0f' % (t.get_name(), t.get_actor_location().z) for t in f6b.tools('HullPlate','server')), 12.0, 1.0, 'FALL')"; sleep 13
$B "server|EvaStatus server"; sleep 0.6
echo "fell-off lines: $(since $M 'fell off the ship' | wc -l) | fell-away lines: $(since $M 'fell away from the ship' | wc -l)"
since $M "Plate:\|Docked at\|EDGE put\|Grab\] .*HullPlate\|EVA jobs (physics)\|rack\|HullPlate.*home\|Lost\|overboard" | grep -v "Bridge\]" | cut -c30-250
since $M "TRK FALL" | cut -c30-250 | sed -n '1p;2p;3p;4p;6p;12p'
