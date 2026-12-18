#!/bin/bash
# F6d test 1 (PIE 2P, Lvl_CargoRun, on the pad): Jake's cockpit walls. The host sits in the pilot seat, the client in the
# copilot seat; shots straight ahead and toward each one's side wall; then both stand behind the seats (Jake's spot) and
# look forward; then the wall scan (f6d.wall_scan: capsule stop on the collision hulls vs on the visible triangles, every
# 10 cm from the bulkhead to the console, both sides) and walking into each wall at three stations.
# Shots: Saved/Shots/ShipLayout/tests/f6d_walls_*_{server,client1,both}.png
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
loadf6b; $B "@py|import importlib, f6d; importlib.reload(f6d)"; sleep 0.5
M=$(mark); echo "MARK $M"
py "d.teleport('server',-58,-2400,-90)"; py "d.teleport('client',58,-2400,-90)"; sleep 1.0
py "p.use('server','FD_PilotSeat')"; py "p.use('client','FD_CopilotSeat')"; sleep 2.5
py "d.set_view('server',-5,-90); d.set_view('client',-5,-90)"; sleep 1.0; capl f6d_walls_seat_ahead
py "d.set_view('server',-10,-160); d.set_view('client',-10,-20)"; sleep 1.0; capl f6d_walls_seat_side
py "d.set_view('server',-25,-200); d.set_view('client',-25,20)"; sleep 1.0; capl f6d_walls_seat_floor
# up out of the seats (E again), stand behind them
py "d.key('server','E',0.2); d.key('client','E',0.2)"; sleep 2.0
py "d.teleport('server',-25,-2330,-90); d.teleport('client',25,-2330,-90)"; sleep 1.2
py "d.set_view('server',-12,-95); d.set_view('client',-12,-85)"; sleep 1.0; capl f6d_walls_behind
py "d.set_view('server',-15,-130); d.set_view('client',-15,-50)"; sleep 1.0; capl f6d_walls_behind_side
py "import f6d; f6d.wall_scan(-1, zs=(60,100,150,200)); f6d.wall_scan(1, zs=(60,100,150,200))"; sleep 1.0
for y in -2260 -2400 -2440; do for s in 1 -1; do py "d.teleport('server',$((s*100)),$y,0); d.walk('server',$((s*400)),$y,look=None,timeout=2.5)"; sleep 3.2
  py "import f6d; p_=d.pawn('server').get_actor_location(); f6d.log('WALKWALL from y $y side $s: stopped at x %.1f y %.1f' % (p_.x, p_.y))"; sleep 0.3; done; done
py "import f6d; f6d.wall_profile(-2260); f6d.wall_profile(-2420)"; sleep 0.5
tail -n +$M $LOG | grep -a "\[F6D\]" | grep -av "Bridge\]" | cut -c60-260
