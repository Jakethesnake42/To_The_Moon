#!/bin/bash
# F6b test 8 (one AUTO Cruise): both thrusters Broken. Each pod tip should droop and turn away from the hull (the port
# tip's X goes more negative, the starboard tip's more positive), the same on both machines. If one turns inward, flip
# that pod's BendOutAxis (layout_place.py). Shot: the server floats outboard of the port pod.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
py "f6b.log('POD Port before ' + f6b.pod_tip_world('Port')); f6b.log('POD Starboard before ' + f6b.pod_tip_world('Starboard'))"
py "import usetrace as u; u.put_still('server',-520,-330,-40); d.look_at('server',(-260,-560,-10),keep=True); u.put_still('client',520,-330,-40); d.look_at('client',(260,-560,-10),keep=True)"; sleep 0.8
capl f6b_pods_intact
echo "BREAK $(mark)"; $B "server|ShipDamage ThrusterLeft Broken" "server|ShipDamage ThrusterRight Broken"; sleep 2.0
py "f6b.log('POD Port broken ' + f6b.pod_tip_world('Port')); f6b.log('POD Starboard broken ' + f6b.pod_tip_world('Starboard'))"
capl f6b_pods_bent
since $M "POD\|Pod\|bend\|Bend" | grep -v "Bridge\]" | cut -c30-260
