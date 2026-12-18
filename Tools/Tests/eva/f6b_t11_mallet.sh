#!/bin/bash
# F6b test 11 (one AUTO Cruise): a lanyard tool let go and grabbed back CYCLES times (default 4) by the client, for lag
# runs (net_lag.sh 100 2). Each cycle: let go (it hangs on its cord, speed tracked: no fling over ~100 cm/s), then up to 3
# Grab presses with the view following the client's own copy. Verbose LogCargoPhysics shows any "[Grab] refused ...
# tolerance" line from the server's check.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "server|log LogCargoPhysics Verbose"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
py "import usetrace as u; u.put_still('client',-520,-1300,300); u.put_still('server',-420,-1000,560)"; sleep 0.6
$B "client|RepairGive ${TOOL:-Mallet}"; sleep 1.2
for c in $(seq 1 ${CYCLES:-4}); do
  echo "CYCLE $c $(mark)"; py "d.look_at('client',(-520,-1700,300))"; sleep 0.3
  py "d.key('client','LeftMouseButton',0.15)"; py "f6b.track(lambda: f6b.tool_line('${TOOL:-Mallet}'), 3.0, ${TRKDT:-0.25}, 'DROP$c')"; sleep 3.3
  py "f6b.follow_tool('${TOOL:-Mallet}')"; sleep 0.5
  for i in 1 2 3; do py "f6b.aim_report('client'); d.key('client','LeftMouseButton',0.2)"; sleep 1.0
    py "f6b.log('CYC$c try$i ' + f6b.tool_line('${TOOL:-Mallet}'))"; sleep 0.4; since $M "CYC$c try.*held True" | grep -q . && break; done
done
py "d.look_at('client',(-520,-1700,300))"
$B "server|log LogCargoPhysics Log"
since $M "CYC\|Grab\] .*\(grabbed\|refused\)" | grep -v "Bridge\]" | cut -c30-260
