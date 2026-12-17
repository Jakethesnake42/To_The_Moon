#!/bin/bash
# F6a hard turn (ship already in manual Cruise, client inside): client EvaOut, on the rail;
# phase A unbraced, hard left 3 s -> expect "thrown off"; phase B braced (LeftCtrl) -> stays; phase C AUTO on -> nothing.
# Usage: t_turn.sh [tag] [phases]
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/eva_lib.sh
T=${1:-turn}; PH=${2:-ABC}
grabrail() { $B "client|EvaOut"; sleep 1.2; py "d.key('client','LeftMouseButton',${1:-12})"; sleep 1.0; }
M=$(mark); echo "MARK $M"
py "f6.mon(60,0.5,'$T')"
if [[ $PH == *A* ]]; then
  grabrail 14; $B "client|EvaStatus"; echo "A $(mark)"
  $B "server|NavInput 0 -1 -1 0"; sleep 1.5; cap6 ${T}_A_turn; sleep 1.5; $B "server|NavInput 0 0 0 0"; sleep 4; cap6 ${T}_A_after; $B "client|EvaStatus"; sleep 4
  $B "server|NavInput 0 1 1 0"; sleep 2.5; $B "server|NavInput 0 0 0 0"; sleep 4
fi
if [[ $PH == *B* ]]; then
  grabrail 14; py "d.key('client','LeftControl',9)"; sleep 0.8; $B "client|EvaStatus"; echo "B $(mark)"
  $B "server|NavInput 0 -1 -1 0"; sleep 1.5; cap6 ${T}_B_braced; sleep 1.5; $B "server|NavInput 0 0 0 0"; sleep 1; $B "client|EvaStatus"; sleep 3
  $B "server|NavInput 0 1 1 0"; sleep 2.5; $B "server|NavInput 0 0 0 0"; sleep 3
fi
if [[ $PH == *C* ]]; then
  grabrail 10; echo "C $(mark)"; $B "server|NavAuto on"; sleep 8; $B "client|EvaStatus"; $B "server|NavAuto off" "server|NavInput 0 0 0 0"; sleep 1
fi
since $M "EVA\]\|Felt motion\|wall bump\|Shove\|shove\|EvaStatus\|ThePower-2388\|Error for\|^A \|^B \|^C " | grep -v "Bridge\|MON $T |" | cut -c30-250 | head -80
echo "CORR $(corr $M)"
