#!/bin/bash
# F6a cycle visuals and locker: both suits back in the locker (shot), client suits (debug), seals the room wheel, clips on,
# CYCLE out while the host watches the inner door porthole from the hold (frost/lamps at about 30/60/90 %), then the
# host suits and watches the client puff just outside the hatch. Screenshots cyc_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/eva_lib.sh
[ "${SKIPGO:-0}" = "1" ] || OUTSIDE=0 goout
M=$(mark); echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 1.5
py "d.teleport('server',-70,-700,180); d.look_at('server',(-200.0,-700.0,120.0))"; sleep 1.2; cap6 cyc_locker_full; grey6 cyc_locker_full_server.png
$B "client|EvaSuit on"; sleep 1; py "d.teleport('client',-230,-560,180)"; sleep 1
py "d.teleport('client',-275,-490,0)"; sleep 1; py "f6.use('client','EVA_Wheel_Room',3.8)"; sleep 4.5
py "d.teleport('client',-380,-560,-90); f6.use('client','EVA_DRing_1',2.0)"; sleep 3
py "d.teleport('server',-100,-490,180); d.look_at('server',(-200.0,-490.0,175.0))"; sleep 1; cap6 cyc_door_sealed
py "d.teleport('client',-380,-450,90); f6.use('client','EVA_CyclePanel_Room',0.3)"; sleep 1.0; C=$(mark)
sleep 0.6; cap6 cyc_frost30; sleep 1.2; cap6 cyc_frost60; sleep 1.3; cap6 cyc_frost90; sleep 2; cap6 cyc_open_porthole
py "d.look_at('server',(-200.0,-575.0,173.0))"; sleep 0.8; cap6 cyc_holdpanel_open
$B "server|EvaSuit on"; sleep 0.8; py "d.teleport('server',-400,-510,180)"; sleep 0.8
py "d.set_view('client',0,180); d.walk('client',-640,-510,timeout=3)"; sleep 2.2
py "d.set_view('client',0,0); f5.press('client','SpaceBar',0.1,0.02)"; sleep 1.5
LA="q=d.server_pawn('client').get_actor_location(); d.look_at('server',(q.x,q.y,q.z+30))"
py "$LA"; sleep 0.6; py "$LA; d.set_view('client',-20,60); f5.press('client','SpaceBar',0.1,0.02)"; sleep 0.25; cap6 cyc_puff_seen
sleep 1; py "$LA"; sleep 0.5; cap6 cyc_spacewalker_near
since $M "EVA\]\|refused\|Use complete\|SFX\|Sound" | grep -v "Bridge" | cut -c30-220 | head -30
