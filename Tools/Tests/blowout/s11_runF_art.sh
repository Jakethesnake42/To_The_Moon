#!/bin/bash
# Stage 11 in-level art checks (Docs/Art/Brief_Stage11_Blowout.md section 10), HUD mission lines off. A fresh passenger
# run in AUTO Cruise, roll off. Before: handles from 2 m (rib and cream wall), the CYCLE tiles from 1.5 m unlit, the
# LIFE RING station from the doorway (3 m). Warning (EventBlowout): the door lamp from bulkhead A (12 m) and the
# cockpit DOORS & AIR lens from the pilot seat, the room tile lit. After: P-01..P-03 ejected and placed at 5/10/15 m
# behind the door, seen from the doorway (ring stages via RingTimer). Shots s11_F_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
[ "${SKIPGO:-0}" = "1" ] || bcruise
M=$(mark); echo "MARK $M"
$B "server|MissionHUD" "client|MissionHUD"; sleep 0.5
# handles from 2 m: Rib600_P (a rib) for the host, CabinAft_S (cream wall) for the client
py "d.teleport('server',-30,-820,90); d.look_at('server',(-188,-820,150))"; py "d.teleport('client',-80,-1634,90); d.look_at('client',(-60,-1634,140))"; sleep 1
py "s11.log('H %s' % str(f6.zone('server','BO_Handle_Rib600_P'))); s11.log('H2 %s' % str(f6.zone('server','BO_Handle_CabinAft_S')))"; sleep 0.5
H1=$(tail -40 $LOG | grep -a "\[S11\] H " | tail -1 | grep -o "x: [-0-9.]*, y: [-0-9.]*, z: [-0-9.]*" | tr -d 'xyz:,')
H2=$(tail -40 $LOG | grep -a "\[S11\] H2 " | tail -1 | grep -o "x: [-0-9.]*, y: [-0-9.]*, z: [-0-9.]*" | tr -d 'xyz:,')
echo "H1 $H1 / H2 $H2"
set -- $H1; py "d.teleport('server',$1+(200 if $1<0 else -200),$2,90); d.look_at('server',($1,$2,$3))"
set -- $H2; py "d.teleport('client',$1-200 if $1>0 else $1+200,$2-60,90); d.look_at('client',($1,$2,$3))"; sleep 1.2
cap11 s11_F_handles_2m
# tiles from 1.5 m (unlit): host at the hold tile, client at the room tile
py "d.teleport('server',-60,-470,90); d.look_at('server',(-197,-440,196))"; py "d.teleport('client',88,-1780,90); d.look_at('client',(88,-1629,196))"; sleep 1.2
cap11 s11_F_tiles_unlit
# the LIFE RING station from the doorway (3 m): host at the door looking at the board
py "d.teleport('server',20,-430,90); d.look_at('server',(191,-700,230))"; sleep 1.2; cap11 s11_F_station_3m
# the warning: host at bulkhead A looking at the door lamp, client in the pilot seat looking at the console lamps
py "d.teleport('server',0,-1560,-90); d.look_at('server',(0,-423,297))"; py "d.teleport('client',-58,-2470,-90); d.look_at('client',(61,-2584,104))"; sleep 1.5
$B "server|EventBlowout"; sleep 0.4; cap11 s11_F_warn_a; sleep 0.45; cap11 s11_F_warn_b
py "d.teleport('client',88,-1780,90); d.look_at('client',(88,-1629,196))"; sleep 0.6; cap11 s11_F_warn_tile
sleep 3
