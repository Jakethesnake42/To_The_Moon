#!/bin/bash
# F7a break-it: the pilot leaves the seat (checklist "Break it", "Pilot leaves the seat mid-cough and mid-weave").
#  A: client pilots, AUTO off, ThrusterLeft Broken, holds right 35% for 6 s, leaves the seat (Space): the server track
#     (yoke back to 0, the pull takes the ship left again, no stuck lean).
#  B: AUTO on, the weave running, EngineBay Holed; NavSputter long; the client leaves mid-cough; AUTO off then on during
#     the next cough: FD lines (cap, lean, weave) a few s after.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source flight/f7a_lib.sh
loadf7a; M0=$(mark); echo "MARK $M0"
FIELD=off lcruise; M=$(mark)
if [ -z "$SKIPA" ]; then py "f7a.seat('client')"; sleep 2; $B "server|NavAuto off" "server|ShipDamage ThrusterLeft Broken"; sleep 1
py "f7a.hold('client', 0.35, 6); f7a.track(16, 0.5, ('server',), 'LS')"; sleep 6.2
U=$(mark); py "f7a.release('client'); f7a.unseat('client')"; sleep 10
echo "== A track (yoke / roll / yaw rate / lane), the client leaves at $U"
tail -n +$M $LOG | grep -a "FD LS server\|leaves the seat\|Pilot\] .*left\|left the seat" | grep -av Bridge | sed 's/.*FD LS server mode [A-Z]* //' | cut -c1-140
fi; echo "== B"; [ -n "$SKIPA" ] && $B "server|ShipDamage ThrusterLeft Broken"; py "f7a.seat('client')"; sleep 2; $B "server|NavAuto on"; sleep 3; $B "server|ShipDamage EngineBay Holed"; sleep 1.5
Q=$(mark); $B "server|NavSputter long"; sleep 0.2; py "f7a.unseat('client')"; sleep 3
$B "server|NavSputter long"; sleep 0.2; $B "server|NavAuto off"; sleep 0.3; $B "server|NavAuto on"; sleep 4
py "f7a.fd('server','B'); f7a.fd('client','B')"; sleep 0.5
since $Q "\[FlyDamage\]\|FD B \|AUTO\b.*on\|AUTO\b.*off\|leaves the seat" | grep -av "Bridge\]" | cut -c40-300 | head -30
