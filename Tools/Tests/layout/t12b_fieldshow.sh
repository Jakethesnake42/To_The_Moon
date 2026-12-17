#!/bin/bash
# NavFieldShow with the field on (the debug draw only runs while the field actor updates): host outside parked like
# e_pods and over the starboard flank; both machines' shots.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || FIELD="on seed 42" lmanual
loadlt
M=$(mark); echo "MARK $M"
$B "server|NavFieldShow on" "client|NavFieldShow on"; sleep 1
$B "server|EvaOut"; sleep 1.5; py "f6.put_pawn('server',-700,-150,60); d.look_at('server',(-310.0,-450.0,50.0))"; sleep 1; capl t12_fieldshow_pods
py "f6.put_pawn('server',600,-1200,500); d.look_at('server',(0.0,-1400.0,150.0))"; sleep 1; capl t12_fieldshow_side
py "f6.put_pawn('server',-500,-3200,350); d.look_at('server',(0.0,-2400.0,200.0))"; sleep 1; capl t12_fieldshow_nose
$B "server|NavFieldShow off" "client|NavFieldShow off"; $B "server|EvaIn"; sleep 1
since $M "Field debug\|Field\]" | grep -v Bridge | cut -c30-200 | head
