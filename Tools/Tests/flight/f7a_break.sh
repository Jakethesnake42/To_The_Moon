#!/bin/bash
# F7a break-it and late join (checklist "Break it", F7a.8 "Join late"). One fresh cargo Cruise (field off, 45 s):
#  1 ThrusterLeft Broken, Fixed, Broken again within 1 s: FlyDamage / relight lines, lamps, the pull back.
#  2 NavFlyDamageOff on with the pod Broken: no pull (NavFlyDamage), off: the pull back.
#  3 EngineBay Holed, NavSputter (cough), NavJunk tray + foil, ThrusterRight Dented, then a relight (ThrusterLeft Fixed);
#    12 s later the client reconnects: its lamps, junk spots and red line on join, and any [PA] / cough / relight / SND
#    on the client after the join (expect none).
#  4 MissionStart mid-cough (NavSputter long, MissionStart at once): cap and cough state after, FlyDamage lines.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source flight/f7a_lib.sh
$B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva'); import importlib, f6d; importlib.reload(f6d)"
loadf7a; M0=$(mark); echo "MARK $M0"
FIELD=off lcruise; M=$(mark)
py "f7a.events('server'); f7a.events('client')"
echo "== 1 fix and re-break"; $B "server|ShipDamage ThrusterLeft Broken"; sleep 3
B1=$(mark); $B "server|ShipDamage ThrusterLeft Fixed"; sleep 0.5; $B "server|ShipDamage ThrusterLeft Broken"; sleep 2
py "f7a.lamps('server','rebreak'); f7a.lamps('client','rebreak'); f7a.fd('server','rebreak'); f7a.fd('client','rebreak')"; sleep 0.5
since $B1 "\[FlyDamage\]\|\[PA\]\|EVENT\|LAMPS\|FD rebreak" | grep -av "Bridge\]" | cut -c40-260
echo "== 2 NavFlyDamageOff"; B2=$(mark); $B "server|NavFlyDamageOff on"; sleep 1.5; nfd >/dev/null; py "f7a.fd('server','dmgoff')"
$B "server|NavFlyDamageOff off"; sleep 1.5; py "f7a.fd('server','dmgon')"; sleep 0.5
since $B2 "\[FlyDamage\]\|FD dmgo\|NavFlyDamage: \|FlyDamage: " | grep -av "Bridge\]" | cut -c40-260
echo "== 3 late join"; $B "server|ShipDamage EngineBay Holed" "server|ShipDamage ThrusterRight Dented"; sleep 1
$B "server|NavSputter"; sleep 1.5; $B "server|NavJunk tray"; sleep 1; $B "server|NavJunk foil"; sleep 1
$B "server|ShipDamage ThrusterLeft Fixed"; sleep 12
py "f7a.lamps('client','prejoin'); f7a.junk('client','prejoin')"
J=$(mark); echo "JOIN_MARK $J"; $B "client|reconnect"; sleep 9
py "f7a.lamps('client','joined'); f7a.junk('client','joined'); f7a.fd('client','joined')"; snd client join; sleep 0.5
since $J "\[PA\]\|cough\|back online\|LAMPS\|JUNK\|FD joined\|Login\|Join\|EVENT" | grep -av "Bridge\]" | cut -c40-300
echo "== 4 MissionStart mid-cough"; B4=$(mark); $B "server|NavSputter long"; sleep 0.25; $B "server|MissionStart Cargo"; sleep 2
py "f7a.fd('server','restart'); f7a.fd('client','restart'); f7a.lamps('server','restart')"; nfd >/dev/null; sleep 0.5
since $B4 "\[FlyDamage\]\|FD restart\|LAMPS restart\|FlyDamage: \|Mission\] " | grep -av "Bridge\]" | cut -c40-280 | head -20
