#!/bin/bash
# Stage 11 test library (the rear door blowout and the rescue; Docs/PassengerExtras_Plan.md section 4). Sources
# shore/s13_lib.sh (bridge B, py, mark, waitlog, since, capl, lcruise, px, f6 ...) and adds s11.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_lib.sh
P="import cargo_driver as d, pf_driver as p, f5, f6, lt, f7a, s13, s13_nav, px, s11"
loads11() { loads13; $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout'); import importlib, s11; importlib.reload(s11)"; sleep 0.5; }
# blog <mark>: the blowout, pull, ring, outside, tug and payout lines since the mark
blog() { tail -n +$1 $LOG | grep -a "\[Blowout\]\|\[Pull\]\|\[Ring\]\|\[EVA\]\|\[Ship\]\|\[Outside\]\|\[S11\]\|Tug\|tug\|\[PA\]\|PA:\|escue\|Grab\]\|Handle\|handle\|OUTSIDE\|Error for\|Warning: \[" | grep -av "Bridge\]\|LogPython: \[PX\]" | cut -c30-330; }
os() { local m=$(mark); $B "server|OutsideStatus"; sleep 0.8; tail -n +$m $LOG | grep -a "OutsideStatus\|Blowout:\|Roll:\|Record:\|outside\|Outside" | grep -av "Bridge\]" | cut -c50-330; }
# bcruise: a passenger run (4 aboard, seated and belted) launched into Cruise; the roll forced off (EventBlowout fires it)
bcruise() {
  local m=$(mark)
  $B "server|EventBlowoutRoll ${ROLL:-off}"; sleep 0.3
  RUN=Passenger lcruise
  $B "server|PaxBelt All"; sleep 0.5
  echo "BCRUISE ready (mark $m)"
}
# the 2 shots into Saved/Shots/Stage11 (from the ShipLayout/tests copies capl writes)
cap11() { capl "$1" >/dev/null; for t in server client1 both; do cp "/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/${1}_$t.png" "/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Stage11/" 2>/dev/null; done; echo "SHOT $1"; }
# bmanual: bcruise, then manual at throttle 0 until the felt motion is calm (outside, floaters drift at their own speed;
# about 100 s of Flight before the leg backstop)
bmanual() { local m=$(mark); bcruise >/dev/null; $B "server|NavAuto off" "server|NavInput 0 0 0 0"; waitlog $m "calm again" 40 >/dev/null; echo "BMANUAL ready (mark $m)"; }
