#!/bin/bash
# Cabin refit C4: the cockpit jump seats (Docs/ShipLayout_Plan.md 19.5, 19.10). A fresh passenger AUTO Cruise
# (bcruise). The client is the jump-seat sitter (JS_JumpSeat_Port), the host the standing crew. [JS] lines from
# refit_js.py: pan pitch, lamp and fasten meshes, per machine; TRACK lines: each crew pawn's largest move (server world).
#  1 sit: pan down, lamp on, both machines          5 refusal: occupied (the host tries the client's seat)
#  2 Use on the cockpit door from the seat: up,     6 refusal: leading a passenger (the host leads P-03)
#    the door unchanged                             7 shot from beside the pilot seat, the client seated
#  3 Space: up, the pan folds                       8 drop and late join: the host sits stbd, the client reconnects:
#  9 hard bank (AUTO off): seated stays, standing     port frees, the joiner sees stbd down
#    host moves                                    10 EventBlowout: the host standing at row 1 goes, the seated client stays
# LAG=<ms> [LOSS=<pct>] runs it lagged; SKIPGO=1 reuses a running Cruise; SHOTS=0 skips the shot.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/refit_lib.sh
$B "@py|import importlib, refit_js; importlib.reload(refit_js)"; P="$P, refit_js"
js() { py "refit_js.state('$1')"; sleep 0.6; }
sit() { py "d._lookers.clear(); d.teleport('$1', $2, -2490, 90)"; sleep 1.0; py "p.use('$1','$3')"; sleep 1.8; }
[ "${SKIPGO:-0}" = "1" ] || { ROLL=off bcruise >/dev/null; }
[ -n "$LAG" ] && bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh $LAG ${LOSS:-2}
M0=$(mark); echo "MARK $M0"
echo "== 1 sit"; js before; sit client -120 JS_JumpSeat_Port; js sat
echo "== 2 Use on the cockpit door"; py "p.use('client','FD_CockpitDoor')"; sleep 2.0; js after_door_use
echo "== 3 Space"; sit client -120 JS_JumpSeat_Port; js sat2; py "d.key('client','SpaceBar')"; sleep 1.8; js after_space
echo "== 5 occupied"; sit client -120 JS_JumpSeat_Port; sit server -120 JS_JumpSeat_Port; js occupied
echo "== 6 leading a passenger"
$B "server|SeatBeltSign off"; sleep 0.5; $B "server|PaxUnbelt P-03"; sleep 0.3; $B "server|PaxStand P-03"; sleep 1
py "px.place('P-03', 60, -2500, 125, 90)"; sleep 1.5
py "d._lookers.clear(); px.face('server','P-03',90)"; sleep 1.2; py "px.aim('server','P-03',20)"; sleep 0.4; py "d.key('server','LeftMouseButton')"; sleep 1.2
py "d._lookers.clear(); p.use('server','JS_JumpSeat_Stbd')"; sleep 1.8; js leading
py "d.key('server','LeftMouseButton')"; sleep 1; $B "server|PaxSeat P-03"; sleep 1; $B "server|PaxBelt P-03"; $B "server|SeatBeltSign on"; sleep 0.5
if [ "${SHOTS:-1}" = "1" ]; then
  echo "== 7 shot from beside the pilot seat (client seated port)"
  py "d._lookers.clear(); d.teleport('server', -20, -2660); d.look_at('server', (-60, -2415, 110), keep=True)"; sleep 1.8
  capr r_jumpseats_pilot${LAG:+_lag$LAG}; py "d._lookers.clear()"
fi
echo "== 8 drop and late join"
sit server 120 JS_JumpSeat_Stbd; js both_seated
$B "client|reconnect"; sleep 16; js after_reconnect
py "d.key('server','SpaceBar')"; sleep 1.5
sit client -120 JS_JumpSeat_Port; js resat
echo "== 9 hard bank: host standing in the cockpit aisle"
py "d._lookers.clear(); d.teleport('server', 0, -2560, 90)"; sleep 1
$B "server|NavAuto off" "server|NavInput 0 0 0 0"; sleep 2
py "refit_js.track(9, 'bank')"; $B "server|NavInput 0 1 1 0"; sleep 3; $B "server|NavInput 0 -1 -1 0"; sleep 3; $B "server|NavInput 0 0 0 0"; sleep 4
js after_bank
echo "== 10 blowout: host standing at row 1 (aisle), client seated"
py "d.teleport('server', 0, -1880, -90)"; sleep 1.5
py "refit_js.track(10, 'blowout')"; $B "server|EventBlowout"; sleep 11; js after_blowout
py "refit_js.pos('after_blowout')"; sleep 0.5
tail -n +$M0 $LOG | grep -a "\[JS\]\|\[Deck\]\|CockpitDoor\|\[Door\]\|Use begin.*\(Jump\|Cockpit\)\|refus\|out of the rear door\|stays aboard" | grep -av "Bridge\]" | cut -c30-300
[ -n "$LAG" ] && bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh 0 0
