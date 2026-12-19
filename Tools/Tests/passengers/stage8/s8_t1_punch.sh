#!/bin/bash
# Stage 8 test 1 (PIE 2P, Lvl_PassengerRun, after bcruise or SKIPGO=1 on a flying passenger run): the ticket check.
# The client looks at the repeater over the inner door (SOULS ABOARD 5: shot s8_souls). The host takes the ticket punch off
# the purser's hook board (real Grab) and punches all four passengers (real Use, 1.3 s hold): during each hold the
# passenger holds the pass out (STATE: pass True on both machines), the lever squeezes (LEVER peak on both), the puncher
# sees the 2 s pass card (shot s8_passcard_<id>), both screens show the tick by the mood face (shot s8_ticks). Then a
# second punch on P-01 ("Already punched."). Shot s8_hookboard: the hook board with the punch on it, before the grab.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
M=$(mark); echo "MARK $M"
$B "server|MissionHUD toggle" "client|MissionHUD toggle"
# the repeater and the hook board
py "d._lookers.clear(); d.teleport('client', 0, -1980, 90); d.teleport('server', 40, -2300, -90)"; sleep 1.2
py "d.look_at('client', (0,-1625,300), True); d.look_at('server', (85,-2390,165), True)"; sleep 1.2
cap8 s8${PFX:-}_souls
py "d._lookers.clear(); d.teleport('server', 60, -2310, -90)"; sleep 1
py "d.look_at('server', (75,-2384,156), True)"; sleep 1
cap8 s8${PFX:-}_hookboard
py "d._lookers.clear(); import f5; f5.grab('server', None)"; sleep 1.5
py "s8.punch('GRAB')"; sleep 0.5
$B "server|MissionHUD toggle" "client|MissionHUD toggle"
# punch all four (seat stand points are in the aisle at X 0, 25 cm nose-ward of the seat row)
for pid in P-01 P-02 P-03 P-04; do
  case $pid in P-01|P-02) Y=-1790;; *) Y=-1940;; esac
  py "d._lookers.clear(); d.teleport('server', 0, $Y, -90); d.teleport('client', 0, $((Y+200)), -90)"; sleep 1
  py "import s12; s12.use_pax('server', '$pid', 1.3); s8.lever(2.4)"; sleep 0.9
  py "s8.state('HOLD_$pid')"; sleep 0.9
  cap8 s8${PFX:-}_passcard_$pid
  sleep 1.2
done
py "d._lookers.clear(); d.teleport('client', 0, -2150, 90); d.look_at('client', (0,-1920,140), True)"; sleep 1.2
cap8 s8${PFX:-}_ticks
py "d._lookers.clear()"
# a second punch on P-01
py "d.teleport('server', 0, -1790, -90)"; sleep 1
py "import s12; s12.use_pax('server', 'P-01', 1.3)"; sleep 2
$B "server|TicketStatus"; sleep 1
tail -n +$M $LOG | grep -a "\[S8\] PUNCH\|\[S8\] LEVER\|\[S8\] STATE HOLD\|Already punched\|punch\|Punch\|verified\|Ticket\|Use begin\|Use complete\|refus" | grep -av "Bridge\]" | cut -c40-700
