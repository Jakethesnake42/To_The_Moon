#!/bin/bash
# 14a fix retest A1 (2P PIE, Lvl_PassengerRun): MissionStart Mixed, bag L-03 racked within reach of tie-down R2
# (80,-1100), no crate near it: no Strap prompt, Use refused. Then C-01 next to R2: it straps ("Unstrap C-01"). C-03 / C-04
# strapped at L2 / L3, the other bags racked: CARGO STRAPS true, no bag strapped. Shots m14r_a1_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh >/dev/null
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh
M=$(mark); echo "MARK $M"
q() { $B "@py|import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe); $1" >/dev/null; sleep ${2:-0.6}; }
strap() { q "d._lookers.clear(); d.teleport('server', $1, $2, $3); d.look_at('server', ($4, $5, 20), True)" 1.0; [ -n "$6" ] && cap14 "$6"; $B "@py|import cargo_driver as d; d.key('server','E',2.2)"; sleep 3; }
$B "server|EventBlowoutRoll off"; $B "server|MissionStart Mixed"; sleep 2
q "m14probe.place('L-01', 102, -840, 45)"; q "m14probe.place('L-02', 102, -900, 45)"; q "m14probe.place('L-03', 102, -985, 45)"; q "m14probe.place('L-04', 102, -880, 120)" 2
q "d.teleport('client', -60, -2000, 90)"
# 1. R2 with only the bag in reach
strap 80 -1210 90 80 -1100 m14r_a1_r2_bag_only
tail -n +$M $LOG | grep -aE "No crate|strapped|Use begin|Use complete|refus" | grep -av "Bridge\]" | cut -c40-220
# 2. C-01 beside R2: it straps
M2=$(mark)
q "m14probe.place('C-01', 0, -1100, 40)" 2
strap 80 -1210 90 80 -1100
q "d._lookers.clear(); d.teleport('server', 80, -1210, 90); d.look_at('server', (80, -1100, 20), True)" 1.0; cap14 m14r_a1_r2_unstrap_prompt
tail -n +$M2 $LOG | grep -aE "No crate|strapped|refus" | grep -av "Bridge\]" | cut -c40-220
# 3. C-03 at L2, C-04 at L3
q "m14probe.place('C-03', -80, -1035, 40)"; q "m14probe.place('C-04', -80, -1335, 40)" 2
strap 40 -950 180 -80 -950; strap 40 -1250 180 -80 -1250
M3=$(mark); $B "server|ChecklistStatus" "server|ManifestStatus"; sleep 1.5
tail -n +$M2 $LOG | grep -aE "strapped at|No crate" | grep -av "Bridge\]" | cut -c40-220
tail -n +$M3 $LOG | grep -aE "STRAPS|L-0|C-0|Bags" | cut -c40-220
q "d._lookers.clear(); d.teleport('server', 60, -1500, 90); d.set_view('server', -20, 90)" 1; cap14 m14r_a1_hold_strapped
echo "DONE $(mark)"
