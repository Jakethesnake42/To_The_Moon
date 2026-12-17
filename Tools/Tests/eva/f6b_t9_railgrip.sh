#!/bin/bash
# F6b test 9 (one AUTO Cruise): Grab with nothing in the ray still catches the rail, as client and as host. Both float
# 61 cm off the door-arch rail's edge drops (port: client, starboard: host), look out into empty space (the grab ray
# finds no prop) and hold Grab: EvaStatus should show "move rail R.." for both, and "aim" logs what each ray sees.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
py "import usetrace as u; u.put_still('client',-260,-460,0); d.look_at('client',(-700,-300,-250),keep=True); u.put_still('server',260,-460,0); d.look_at('server',(700,-300,-250),keep=True)"; sleep 0.8
py "f6b.aim_report('client'); f6b.aim_report('server')"
echo "GRIP $(mark)"; py "d.key('client','LeftMouseButton',4.0); d.key('server','LeftMouseButton',4.0)"; sleep 2.0
$B "server|EvaStatus"; sleep 2.5
since $M "AIM\|ThePower.*suit ON\|Grab\]" | grep -v "Bridge\]" | cut -c30-260
