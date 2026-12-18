#!/bin/bash
# F6b test 16 (one AUTO Cruise; ends the client's PIE session: restart PIE after): a client leaves with tools clipped to
# its belt outside. The client goes out, takes the mallet and lets it dangle on its cord, then takes the wrench in hand,
# and runs "disconnect". Expect on the server: "[EVA] Lanyard: <pawn> left; <tool> goes back on its hook." for each tool,
# no "Lost overboard" fee, and both tools on their hooks.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.2
py "import usetrace as u; u.put_still('client',-520,-1300,300)"; sleep 0.6
$B "client|RepairGive Mallet"; sleep 1.0; py "d.key('client','LeftMouseButton',0.15)"; sleep 1.5
$B "client|RepairGive Wrench"; sleep 1.0
py "f6b.log('DC before ' + f6b.tool_line('Mallet') + ' || ' + f6b.tool_line('Wrench'))"; $B "server|RepairStatus server"; sleep 0.6
echo "DC $(mark)"; $B "client|disconnect"; sleep 4
py "f6b.log('DC after pcs %s' % sorted(d.pcs()))"; $B "server|RepairStatus server"; sleep 0.8
since $M "DC \|Lanyard\|Fee recorded\|overboard\|Overboard\|hook\|left\|Logout\|RepairStatus.*\(Mallet\|Wrench\)" | grep -v "Bridge\]" | cut -c30-250
