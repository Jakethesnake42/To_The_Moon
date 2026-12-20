#!/bin/bash
# Stage 14c: C-03's freight label from 0.8 m on both Y faces, both machines (2P PIE in Lvl_PassengerRun, 960x540).
# Shots ${PREFIX:-m14c}_label_* in Saved/Shots/Mixed14c, plus a LABEL probe line per machine.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14c; source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh >/dev/null 2>&1
PQ="import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe)"
q() { $B "@py|$PQ; $1" >/dev/null; sleep ${2:-0.6}; }
R=${PREFIX:-m14c}
M=$(mark); $B "server|EventBlowoutRoll off"; $B "server|MissionStart Mixed"; sleep 2
q "m14probe.place('C-03', 0, -1100, 40)" 3; q "m14probe.label('label')" 1
tail -n +$M $LOG | grep -a "LABEL label" | cut -c40-260
q "d._lookers.clear(); d.teleport('server', 0, -1020, -90); d.teleport('client', 0, -1180, 90)" 1.2
q "d.look_at('server', (0, -1100, 60), True); d.look_at('client', (0, -1100, 60), True)" 1.5; cap14 ${R}_label_pY_server_mY_client
q "d._lookers.clear(); d.teleport('server', 0, -1180, 90); d.teleport('client', 0, -1020, -90)" 1.2
q "d.look_at('server', (0, -1100, 60), True); d.look_at('client', (0, -1100, 60), True)" 1.5; cap14 ${R}_label_mY_server_pY_client
q "d._lookers.clear()"
