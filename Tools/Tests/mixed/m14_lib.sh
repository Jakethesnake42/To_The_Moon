#!/bin/bash
# Mixed runs 14a test helpers (Docs/MixedRuns_Plan.md, "14a code, as built"). Source after blowout/s11_lib.sh and
# company/r1_lib.sh (which installs the cargo driver and the payout/r1 helpers).
# cap14 <name>: shots of both PIE windows to Saved/Shots/Mixed14 (waits for the files).
# m14 <py>: run Python in the editor with mixed/ on the path (module m14probe is reloaded each call).
M14SHOTS=${M14SHOTS:-/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14}; mkdir -p $M14SHOTS   # M14SHOTS=.../Mixed14b for stage 14b
M14SRC=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests
cap14() {
  rm -f "$M14SRC/${1}_both.png"; capl "$1" >/dev/null
  for i in $(seq 1 20); do [ -f "$M14SRC/${1}_both.png" ] && break; sleep 0.5; done
  sleep 0.3; for t in server client1 both; do cp "$M14SRC/${1}_$t.png" "$M14SHOTS/" 2>/dev/null; done; echo "SHOT $1"
}
$B "@py|import sys; p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed'; sys.path.insert(0,p) if p not in sys.path else None" >/dev/null
m14() { local m=$(mark); $B "@py|import importlib, m14probe; importlib.reload(m14probe); $1" >/dev/null; sleep ${2:-1}; tail -n +$m $LOG | grep -a "\[M14\]" | cut -c40-600; }
