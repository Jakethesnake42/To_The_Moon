#!/bin/bash
# F6e-3: each thrust key lights its nozzle pair, on both machines, with the loop and a fwip start. The client floats
# clipped behind the door, HOLD off, full tank, looking forward (-Y... yaw -90). Run after f6e_go.sh. TAG = lag level.
# KEYS (default all six). Summary from f6e3_sum.py.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e3_lib.sh
loadf6e3; T=${TAG:-l0}; M=$(mark)
$B "client|EvaJets 100"; sleep 0.5
for K in ${KEYS:-W S D A LeftShift LeftControl}; do
  $B "client|EvaHold off"; sleep 0.3
  py "import usetrace as u; u.put_still('client', 0, -300, 250); d.set_view('client', 0, -90)"; sleep 0.8
  py "f6e3.watch('$T$K', 100); d.key('client','$K',0.8)"; sleep 2.4
done
python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e3_sum.py $LOG $M $(for K in ${KEYS:-W S D A LeftShift LeftControl}; do echo $T$K; done)
echo "DONE $(mark)"
