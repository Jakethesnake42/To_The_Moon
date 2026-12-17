#!/bin/bash
# F6a lamps and pilot view: host seated as pilot, client outside clipped (CREW OUT), then EvaUnclip (ADRIFT);
# host stands and looks at the console lamp for both states. Screenshots pilot_* and lamp_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/eva_lib.sh
[ "${SKIPGO:-0}" = "1" ] || OUTSIDE=0 goout
M=$(mark); echo "MARK $M"
py "d.teleport('server',0,-1330,-90); f6.use('server','FD_PilotSeat',0.3)"; sleep 2; $B "server|NavInput off"
$B "client|EvaOut"; sleep 1.5; py "d.set_view('server',-8,-90)"; sleep 1; cap6 pilot_crewout; py "d.set_view('server',-8,-150)"; sleep 1; cap6 pilot_sill
$B "client|EvaUnclip"; sleep 1.5; py "d.set_view('server',-8,-90)"; sleep 1; cap6 pilot_adrift
py "d.key('server','SpaceBar',0.15)"; sleep 1.5
py "lp=f6.act('server','EVA_CrewOutsideLamp'); q=lp.get_actor_location(); d.teleport('server', q.x, q.y+110, -90); f6.aim('server','EVA_CrewOutsideLamp')"; sleep 1.5; cap6 lamp_adrift
$B "client|EvaIn"; sleep 1; $B "client|EvaOut"; sleep 1.5; cap6 lamp_crewout
$B "client|EvaIn"; sleep 1.5; cap6 lamp_off
since $M "EVA\]\|pilot seat\|Seat\|seat\|ADRIFT\|adrift\|Lamp\|lamp\|ERROR" | grep -v "Bridge <-" | cut -c30-250 | head -40
