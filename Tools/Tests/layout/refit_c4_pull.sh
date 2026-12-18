#!/bin/bash
# Cabin refit C4: the blowout pull grid (Docs/ShipLayout_Plan.md 19.8), one person per burst so nobody queues behind
# anyone in the rear doorway (six people at once pile up in it and all end 40-170 cm inside: not a reach test).
# For each Y in YS: a fresh passenger AUTO Cruise (bcruise: passengers seated and belted), the other crew member
# strapped into JS_JumpSeat_Port, WHO (server|client, default server) standing in the aisle at (0, Y) facing forward,
# EventBlowout, then the [Pull] line for WHO: "out of the rear door" or "stays aboard ... from A cm to B cm".
# Expected: rows 1 and 2 (-1850, -2000) out; HF 1750 (-2150) and forward stay. LAG=<ms> [LOSS=<pct>] runs it lagged.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
WHO=${WHO:-server}; OTHER=client; [ "$WHO" = "client" ] && OTHER=server
for Y in ${YS:--1850 -2000 -2080 -2150 -2300 -2400}; do
  bcruise >/dev/null
  [ -n "$LAG" ] && bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh $LAG ${LOSS:-2} >/dev/null
  py "d._lookers.clear(); d.teleport('$OTHER', -120, -2490, 90)"; sleep 1; py "p.use('$OTHER','JS_JumpSeat_Port')"; sleep 1.8
  py "d.teleport('$WHO', 0, $Y, -90)"; sleep 2
  M=$(mark); $B "server|EventBlowout"; sleep 9
  echo "== $WHO at Y $Y: $(tail -n +$M $LOG | grep -a "\[Pull\] ThePower.*\(out of the rear door\|stays aboard\)\|\[Pull\] Burst [0-9]* over" | grep -av Bridge | cut -c60-260 | tr '\n' ' ')"
  [ -n "$LAG" ] && bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh 0 0 >/dev/null
done
