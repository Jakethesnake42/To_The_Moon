#!/bin/bash
# Pillbox P1 at lag (editor-operator): bash pb_lagset.sh <ms> <loss%>. Client seated on entry. The client drops (Space),
# the host mans (cord), the client is refused, the host drops, the client mans, then the look test.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/reward/r2c_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mission/s123_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/pb_lib.sh
bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh $1 $2 | tail -1
space() { local m=$(mark) i; for i in 1 2 3 4; do rendw $1; r2py "d.key('$1','SpaceBar',0.15)"; sleep 1.5; since $m "seat is free" | grep -q . && break; done; echo "SPACE $1: $(since $m "drops out" | cut -c40-200 | head -1)"; sleep 2.5; }
space client
cord server
cord client 4 0 -2020
space server
cord client
bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/pb_look.sh look$1
