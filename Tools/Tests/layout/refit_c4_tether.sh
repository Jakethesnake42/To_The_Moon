#!/bin/bash
# Cabin refit round 2: the windshield job route on the 32 m line (tether wrap fitted to the real nose cone). Manual
# passenger Cruise (lmanual; SKIPGO=1 reuses one), the client outside on reel 1, moved still along the port flank to the
# nose JobPoint (usetrace.nose_spot2). At each stop, on both machines: lt.cable (hull crossings, drawn length) and
# refit_js.cone_clear (crossings of EVA_ShipExt_NoseCone and the line's clearance off it). Shot r2_tether_nose.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/refit_lib.sh
[ "${SKIPGO:-0}" = "1" ] || RUN=Passenger lmanual >/dev/null
loadlt; $B "@py|import importlib, usetrace, refit_js; importlib.reload(usetrace); importlib.reload(refit_js)"; P="$P, refit_js"
M=$(mark); echo "MARK $M"
$B "client|EvaOut"; sleep 1.5
for spot in "flank -300 -1300 250" "fwdflank -300 -2000 260" "shoulder -260 -2550 280"; do
  set -- $spot
  py "import usetrace as u; u.put_still('client', $2, $3, $4)"; sleep 2.5
  py "lt.cable('server','client','$1'); lt.cable('client','client','$1'); refit_js.cone_clear('server','client','$1'); refit_js.cone_clear('client','client','$1')"; sleep 1
done
py "import usetrace as u; s = u.nose_spot2(); u.put_still('client', s.x, s.y, s.z); d.look_at('client',(0.0,-420.0,170.0))"; sleep 3
py "lt.cable('server','client','nose'); lt.cable('client','client','nose'); refit_js.cone_clear('server','client','nose'); refit_js.cone_clear('client','client','nose')"; $B "client|EvaStatus"; sleep 1
py "import usetrace as u; s = u.nose_spot2(); d._lookers.clear(); u.put_still('client', s.x, s.y, s.z); d.look_at('client', (-208, -2540, 275), keep=True)"; sleep 2; capr r2_tether_nose
tail -n +$M $LOG | grep -a "\[JS\] CONE\|CABLE .*hull crossings\|tether [0-9]" | grep -av "Bridge\]" | cut -c40-400
