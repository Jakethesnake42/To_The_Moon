#!/bin/bash
# F6b test 13 (one AUTO Cruise): outside jobs refuse from inside. Nose Junk (tray): the client, inside (no suit), stands in
# the cockpit (COCKPIT: pawn spot, default 0,-2440,125 behind the pilot seats) with the scraper and presses Use (E) at the junk through
# the windshield. CabinPort Dented: the client stands at a cabin porthole (CABIN pawn spot, looking out and down through
# it at CABINLOOK, the dent's Use box below the job point) with the mallet
# and presses E at the dent. Both should refuse: "That's an outside job: suit up and go out through the hold."
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "server|ShipDamage Nose Junk tray" "server|ShipDamage CabinPort Dented"; sleep 0.8
echo "NOSE $(mark)"; $B "client|RepairGive Scraper"; sleep 1.0
py "import usetrace as u; u.put_still('client',${COCKPIT:-0,-2440,125})"; sleep 1.2; py "f6b.look('client','Nose'); f6b.log('NOSE pawn ' + str(d.server_pawn('client').get_actor_location()))"; sleep 0.4
py "f6b.aim_report('client', 400)"; sleep 0.2; py "d.key('client','E',1.0)"; sleep 1.5; capl f6b_inside_nose
echo "CABIN $(mark)"; $B "client|RepairGive Mallet"; sleep 1.0
py "import usetrace as u; u.put_still('client',${CABIN:--150,-1950,125})"; sleep 1.2; py "d.look_at('client',(${CABINLOOK:--240,-1950,118}),keep=True); f6b.log('CABIN pawn ' + str(d.server_pawn('client').get_actor_location()))"; sleep 0.4
py "f6b.aim_report('client', 400)"; sleep 0.2; py "d.key('client','E',1.0)"; sleep 1.5; capl f6b_inside_dent
since $M "NOSE\|CABIN\|AIM\|outside job\|Use begin\|refused\|Hit\b\|Scrape" | grep -v "Bridge\]\|CYCLE now\|Wheel now" | cut -c30-260
