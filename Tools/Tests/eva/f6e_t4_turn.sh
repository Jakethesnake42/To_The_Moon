#!/bin/bash
# F6e-1 test 4 (client outside, clipped, STATION HOLD on behind the rear door; the host flies; TAG = lag level). A gentle
# turn (NavInput 0 0.3 0 0, 5 s), then a hard turn (NavInput 0.5 1 1 0, 6 s), then level: the client's offset from its
# anchor, speed, the hold readout and the tank every second on both copies, the felt-push lines, corrections.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e_lib.sh
loadf6e
T=${TAG:-l0}; M=$(mark); echo "MARK $M"
$B "server|p.NetShowCorrections 1" "client|p.NetShowCorrections 1" "client|ttm.Eva.JetDebug 1"
$B "client|EvaHold off"; sleep 0.3; py "f6e.put('client', 0, 350, 320, 0, 0)"; sleep 0.5; $B "client|EvaJets 100"; sleep 0.3; $B "client|EvaHold on"; sleep 4
py "f6e.ref('client','${T}TN')"; ej client | grep -a jets | sed 's/.*jets/jets/' | cut -c1-110
turn() { # $1 tag $2 navinput $3 secs
  local a=$(mark); $B "server|NavInput $2"; for i in $(seq 1 $3); do sleep 1; py "f6e.snap('${T}TN','$1 +${i}s')"; done
  [ "$1" = hard ] && cape f6e_${T}_hardturn
  ej client | grep -a jets | sed 's/.*jets/jets/' | cut -c1-110
  $B "server|NavInput 0 0 0 0"; for i in 1 2 3 4 5 6; do sleep 1; py "f6e.snap('${T}TN','$1 level +${i}s')"; done
  ej client | grep -a jets | sed 's/.*jets/jets/' | cut -c1-110
  echo "TURN $1 corrections $(cc $a) [$(ccl $a)]"
  py "f6e.ref('client','${T}TN')"
}
turn gentle "0 0.3 0 0" 5
turn hard "0.5 1 1 0" 6
echo "== snaps"; sed -n "${M},\$p" $LOG | grep -a "\[F6E\] ${T}TN SNAP\|felt\|Felt\|grip\|slid\|re-anchor\|anchor" | grep -av "Bridge\]\|EvaStatus\|Display" | cut -c50-230
echo "DONE $(mark)"
