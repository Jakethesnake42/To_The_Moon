#!/bin/bash
# Cabin refit round 4 (PIE 2P, Lvl_PassengerRun or Lvl_CargoRun): the suit colour board above the cabin suit locker
# (EVA_SuitColourBoard at locker-local (2,0,172), about (-197,-1730,207), flush on the wall, 7.5 deg lean).
# From 1 m (X -97) the client reads the board prompt ("Suit colour: X. Change to Y") and the cabinet prompt ("Put on a
# space suit (2 left), your colour: X (change it on the board above)"): shots r4_board_prompt / r4_locker_prompt.
# Then the client uses the board (real E) and looks at the cabinet again: the prompt must name the new colour
# (r4_locker_after). The host stands at the cabinet too: its prompt names its own colour. Then the client suits up at the
# locker (real E hold) and LOOK lines show the suit in the client's colour on both machines.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/refit_lib.sh
$B "@py|import importlib, f6d; importlib.reload(f6d)"; P="$P, f6d"
BOARD="(-197,-1730,207)"; CAB="(-160,-1730,120)"
[ "${SKIPGO:-0}" = "1" ] || bcruise >/dev/null
M=$(mark); echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
$B "server|EvaColour orange"; sleep 0.3; $B "client|EvaColour blue"; sleep 0.8
py "d._lookers.clear(); d.teleport('client', -97, -1730, 180); d.teleport('server', -95, -1660, 200)"; sleep 1.2
py "d.look_at('client', $BOARD, True); d.look_at('server', $CAB, True)"; sleep 1.0
capr r4_board_prompt
py "f6d.looks('B0')"; sleep 0.3
py "d.look_at('client', $CAB, True)"; sleep 1.0
capr r4_locker_prompt
py "d._lookers.clear(); p.use('client','EVA_SuitColourBoard')"; sleep 1.5
py "d.look_at('client', $BOARD, True)"; sleep 1.0
capr r4_board_after
py "d.look_at('client', $CAB, True)"; sleep 1.0
capr r4_locker_after
py "f6d.looks('B1')"; sleep 0.3
py "d._lookers.clear(); p.use('client','EVA_SuitLocker', 6.0)"; sleep 7.5
py "f6d.looks('B2')"; sleep 0.3
py "d.look_at('client', $CAB, True)"; sleep 0.8
capr r4_suited
py "d._lookers.clear()"
tail -n +$M $LOG | grep -a "LOOK\|olour\|suit\|Suit\|Use begin\|Use complete" | grep -av "Bridge\]" | cut -c30-330
