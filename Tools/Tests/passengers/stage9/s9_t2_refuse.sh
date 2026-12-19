#!/bin/bash
# Stage 9 test 2 (Docs/PassengerExtras_Plan.md section 6): a forced refusal, then Express Disembarkation.
# FRESH=1: a new passenger run in Cruise first (else it runs on in the current run, e.g. after s9_t1_buy.sh).
# A stowaway revealed from the rack, tired and seated (s8_seatstow.sh); OfferRoll Refuse; the host offers the book
# (1.3 s Use): "I'll take my chances."; a second offer: "They already said no.". The client takes its hand (Grab), leads
# it through the inner door into the hold, lets go at Y -1250 (it sulks 5 s), walks back to the cabin and seals the inner
# door (2.4 s on the cabin-side wheel). The host pulls the lever for real from 1.2 m back (hold E 2.4 s) while the client
# watches from 3 m: shots s9_pull_guard (1 s into the hold) and s9_pull_fired (just after the fire). The log shows the
# bounty, the recharge fee, Gibby's line, then the auto cycle-in 30 s later (waits up to 45 s; NOWAIT=1 stops before it).
# LAGTAG names the shots.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_lib.sh
T=${LAGTAG:-}
sealed() { local m=$(mark); $B "server|EvaStatus" >/dev/null; sleep 0.6; tail -n +$m $LOG | grep -aq "inner door SEALED"; }
M=$(mark); echo "MARK $M"
if [ "${FRESH:-1}" = "1" ]; then
  bcruise >/dev/null
  # the run's own roll may have hidden one already (chance 0.5): reveal that one, else spawn one, so only one is loose
  tail -n +$M $LOG | grep -aq "Run roll .*: 1 stowaway" || { $B "server|StowawaySpawn ${SPOT:-Rack}"; sleep 1; }
else
  $B "server|StowawaySpawn ${SPOT:-Rack}"; sleep 1
fi
$B "server|StowawayReveal"; sleep 2
bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_seatstow.sh
$B "server|OfferRoll Refuse"; sleep 0.5
# the book: off hook B unless the host has it already
B0=$(mark); py "s9.book_holder('PRE')"; sleep 0.6
if ! tail -n +$B0 $LOG | grep -aq "BOOKHELD PRE server"; then
  py "d._lookers.clear(); d.teleport('server', 60, -2310, -90)"; sleep 1
  py "d.look_at('server', (95,-2385,158), True)"; sleep 1
  py "d._lookers.clear(); import f5; f5.grab('server', None)"; sleep 1.5
fi
py "s9.book_holder('OFFER')"; sleep 0.3
# the offer, then a second one
py "d._lookers.clear(); s9.beside('server')"; sleep 1.2
O=$(mark); offer9 "offered a walk-up ticket"
waitlog $O "OfferRoll \(Buy\|Refuse\)" 8 >/dev/null; sleep 1.0
cap9 s9${T}_refuse
sleep 2.5
offer9 "already said no"; sleep 0.5
# the client leads it into the hold and lets go
py "d._lookers.clear(); s8.near_stow('client', 85); d.teleport('server', 150, -1760, 90)"; sleep 0.8
for g in 1 2 3; do py "s8.aim_stow('client', 10, True)"; sleep 0.8; G=$(mark); py "d._lookers.clear(); f5.press('client','LeftMouseButton',0.15,0.0)"; sleep 1.2; tail -n +$G $LOG | grep -aq -- "-> Leading" && { echo "LEAD ok $g"; break; }; done
py "s8.track(30, 0.5, 'T2LEAD$T')"
py "d.walk('client', 0, -1750, look='forward', speed=0.6)"; sleep 4
py "d.walk('client', 0, -1450, look='forward', speed=0.6)"; sleep 3.5
py "d.walk('client', 0, -1250, look='forward', speed=0.6)"; sleep 2.5
S=$(mark); py "f5.press('client','LeftMouseButton',0.15,0.0)"; sleep 0.4
# back out to the cabin and seal (the cabin-side wheel, EVA_Wheel_Hold's Use box at Y -1643)
py "d._lookers.clear(); d.teleport('client', 0, -1730, 90)"; sleep 0.6
py "p.use('client','EVA_Wheel_Hold', 2.4)"; sleep 3.4
sealed && echo "SEALED (inner door) $(($(date +%s)))" || echo "NOT SEALED"
# the pull: host 1.2 m back, the client at 3 m
py "d._lookers.clear(); d.teleport('server', 110, -1745, 90); d.teleport('client', -90, -1900, 60)"; sleep 1.2
py "d.look_at('server', (86,-1647,282), True); d.look_at('client', (100,-1625,255), True)"; sleep 1
L=$(mark); py "f5.press('server','E',${PULL:-2.4},0.25); s9.watch(5.0, 0.25, 'PULL$T')"
sleep 1.25; cap9 s9${T}_pull_guard
waitlog $L "Express Disembarkation lever by" 6 >/dev/null; sleep 0.15
cap9 s9${T}_pull_fired
sleep 3.5; py "s9.hats('OUT')"
# the floater through the inner door's porthole (cabin side)
py "d._lookers.clear(); s9.look_stow('client', 0, -1665); s9.look_stow('server', 30, -1680)"; sleep 1.5
cap9 s9${T}_float_porthole
sleep 1; $B "server|AirlockStatus" "server|TicketStatus" "server|OutsideStatus"; sleep 1
[ "${NOWAIT:-0}" = "1" ] && exit 0
echo "WAIT auto cycle-in"; waitlog $L "Lever auto cycle in" 45 >/dev/null; sleep 2
$B "server|AirlockStatus"; sleep 1
tail -n +$M $LOG | grep -a "HAT OUT\|LOOKSTOW\|BOOKHELD\|BESIDE\|\[S9\] W\|\[S9\] WATCH\|\[Stowaway\]\|Mr. Nobody\|already said\|chances\|sulk\|Sulk\|Wheel\|wheel\|\[Lever\]\|Lever\|lever\|\[PA\]\|PA:\|Gibby\|thanks you\|OUTSIDE\|\[Outside\]\|ounty\|echarge\|Express\|\[Blowout\]\|\[Pull\]" | grep -av "Bridge\]\|LogPython: \[PX\]\|slip-past\|\[S8\] ST" | cut -c40-330
tail -n +$S $LOG | grep -a "\[S8\] ST T2LEAD" | awk 'NR%4==1' | cut -c60-250 | head -16
