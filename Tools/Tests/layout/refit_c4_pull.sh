#!/bin/bash
# Cabin refit C4 / round 2: the blowout pull grid (Docs/ShipLayout_Plan.md 19.8), one person per burst so nobody queues
# behind anyone in the rear doorway (six people at once pile up in it and all end 40-170 cm inside: not a reach test).
# For each Y in YS: a fresh passenger AUTO Cruise (bcruise: passengers seated and belted), the other crew member
# strapped into JS_JumpSeat_Port, WHO (server|client, default server) standing in the aisle at (0, Y) facing forward,
# p.NetShowCorrections 1 on both machines, EventBlowout. Prints for WHO: the [Pull] line ("out of the rear door" or
# "stays aboard ... from A cm to B cm"), CT lines (Y and speed every 0.5 s, server world and the walker's own) and every
# client correction ("Error for") with its time after the burst start.
# Round 2 expected (physics-netcode's shaped pull): -1850 / -2000 out by about 2.6 s; -2080 out on the host (near the
# line); -2150 stays more than 2 m inside; -2300 / -2400 stay, dragged only about 2-3.5 m. LAG=<ms> [LOSS=<pct>].
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
$B "@py|import importlib, refit_js; importlib.reload(refit_js)"; P="$P, refit_js"
WHO=${WHO:-server}; OTHER=client; [ "$WHO" = "client" ] && OTHER=server
ts() { echo "$1" | sed -n 's/^\[[0-9.]*-\([0-9]*\)\.\([0-9]*\)\.\([0-9]*\):\([0-9]*\)\].*/\1 \2 \3 \4/p' | awk '{printf "%.3f", $1*3600+$2*60+$3+$4/1000}'; }
for Y in ${YS:--1850 -2000 -2080 -2150 -2300 -2400}; do
  G=$(mark); bcruise >/dev/null
  if tail -n +$G $LOG | grep -aq "NO PC for server"; then echo "== PIE GONE before Y $Y: stopping"; exit 3; fi
  [ -n "$LAG" ] && bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh $LAG ${LOSS:-2} >/dev/null
  $B "server|p.NetShowCorrections 1" "client|p.NetShowCorrections 1"
  py "d._lookers.clear(); d.teleport('$OTHER', -120, -2490, 90)"; sleep 1; py "p.use('$OTHER','JS_JumpSeat_Port')"; sleep 1.8
  py "d.teleport('$WHO', 0, $Y, -90)"; sleep 2
  M=$(mark); $B "server|EventBlowout"; py "refit_js.crewtrack('$WHO', 7.0, 0.5, 'Y$Y')"; sleep 9
  echo "== $WHO at Y $Y ${LAG:+(lag $LAG/${LOSS:-2})}"
  tail -n +$M $LOG | grep -a "\[Pull\] ThePower.*\(out of the rear door\|stays aboard\)\|\[Pull\] Burst [0-9]* over\|sliding on after the burst\|ThePower.*[Aa]drift\|\[EVA\] ThePower.*ejected" | grep -av "Bridge\|aboard: 0 cm travelled" | cut -c60-260
  echo "   track (s after EventBlowout | Y, speed):"; tail -n +$M $LOG | grep -a "\[JS\] CT Y" | grep -av Bridge | sed 's/.*\[JS\] CT Y[-0-9]* //; s/server (/srv (/; s/client (/cli (/' | tr '\n' ';' | fold -w 200 | sed 's/^/     /'; echo
  B0=$(tail -n +$M $LOG | grep -a "\[Pull\] Burst [0-9]* (" | head -1); T0=$(ts "$B0")
  NC=0; while IFS= read -r l; do NC=$((NC+1)); [ $NC -le 6 ] && echo "   corr +$(awk -v a=$(ts "$l") -v b=$T0 'BEGIN{printf "%.2f", a-b}') s: $(echo "$l" | cut -c30-200)"; done < <(tail -n +$M $LOG | grep -a "Error for")
  echo "   corrections: $NC"
  $B "server|p.NetShowCorrections 0" "client|p.NetShowCorrections 0"
  [ -n "$LAG" ] && bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh 0 0 >/dev/null
done
true
