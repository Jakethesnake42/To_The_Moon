#!/bin/bash
# F6e-1: the client's tank through one hard turn (NavInput 0.5 1 1 0 for 6 s, then level), sampled from EvaStatus about every
# 0.8 s with a clock, plus the hold state and the push it is fighting. Prints the peak burn per second between samples, overall
# and while catching (the hold braking after "station hold catching"). Run after f6e_go.sh, with the client outside.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e_lib.sh
loadf6e
OUT=/tmp/f6e_trace.txt; : > $OUT
st() { local m=$(mark); $B "client|EvaStatus"; sleep 0.45
  local l=$(tail -n +$m $LOG | grep -a "jets [0-9]" | grep -av Bridge | grep -a "Client ToTheMoon" | head -1)
  local ts=$(echo "$l" | sed 's/^\[[0-9.]*-\([0-9]*\)\.\([0-9]*\)\.\([0-9]*\):\([0-9]*\).*/\1 \2 \3 \4/' | awk '{printf "%.2f", $1*3600+$2*60+$3+$4/1000}')
  echo "$1 $ts $(echo "$l" | grep -o "jets [0-9]*%[^|]*| hold [^|]*| thrust [^|]*" | head -1)" | tee -a $OUT; }
$B "client|EvaHold off"; sleep 0.3; py "f6e.put('client', 0, 350, 320, 0, 0)"; sleep 0.5; $B "client|EvaJets 100"; sleep 0.3; $B "client|EvaHold on"; sleep 4
for i in 1 2; do st pre; done; $B "server|NavInput 0.5 1 1 0"; for i in $(seq 1 8); do st turn; done
$B "server|NavInput 0 0 0 0"; for i in $(seq 1 18); do st lvl; done
awk '{t=$2; j=$4+0; if (NR>1 && t>pt) {r=(pj-j)/(t-pt); if (r>pk) pk=r; if ($0 ~ /braking/ && $1=="lvl" && r>pc) pc=r} pt=t; pj=j}
  END {printf "PEAK burn %.1f %%/s overall, %.1f %%/s in the braking samples after levelling\n", pk, pc}' $OUT
echo "DONE $(mark)"
