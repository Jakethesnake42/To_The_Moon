#!/bin/bash
# Stage 9 test 1 (Docs/PassengerExtras_Plan.md section 6): a forced buy. A fresh passenger run in Cruise, a stowaway revealed
# from the rack, tired and seated in row 3 (s8_seatstow.sh), OfferRoll Buy; the host takes the walk-up ticket book off hook B
# (real Grab) and holds Use 1.3 s on the seated stowaway. The client watches from 95 cm in front (s9.front_cam): shots s9_thinking (1.5 s into the
# 3 s beat), s9_buy_cash (0.8 s after the roll lands: the cash wad), s9_buy_pass (2.8 s: the punched pass). Then
# TicketStatus (it is a passenger now, mood 60, belted). The mission HUD is left as it is (hide it first for clean shots). FRESH=0 skips the new run and the stowaway (one already seated).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_lib.sh
M=$(mark); echo "MARK $M"
if [ "${FRESH:-1}" = "1" ]; then
  bcruise >/dev/null
  # the run's own roll may have hidden one already (chance 0.5): reveal that one, else spawn one, so only one is loose
  tail -n +$M $LOG | grep -aq "Run roll .*: 1 stowaway" || { $B "server|StowawaySpawn ${SPOT:-Rack}"; sleep 1; }
  $B "server|StowawayReveal"; sleep 2
  bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_seatstow.sh
fi
$B "server|OfferRoll ${ROLL:-Buy}"; sleep 0.5
# the book off hook B
py "d._lookers.clear(); d.teleport('server', 60, -2310, -90)"; sleep 1
py "d.look_at('server', (95,-2385,158), True)"; sleep 1
py "d._lookers.clear(); import f5; f5.grab('server', None)"; sleep 1.5
py "s9.book('GRAB')"; sleep 0.5
# the offer: host in the aisle beside row 3, the client in front of the stowaway (the seats face aft, +Y)
py "d._lookers.clear(); d.teleport('server', 0, ${HY:--2085}, -90)"; sleep 1
py "s9.front_cam('client', ${CDIST:-95}, ${CSIDE:-0}, ${LOOKDZ:--45})"; sleep 1.2
O=$(mark); py "s9.beats(14.0, 'OFFER')"; offer9 "offered a walk-up ticket"; sleep 0.0
cap9 s9${PFX:-}_thinking
waitlog $O "OfferRoll \(Buy\|Refuse\)" 6 >/dev/null; sleep 0.8
cap9 s9${PFX:-}_${ROLL:-buy}_cash
sleep 1.6
cap9 s9${PFX:-}_${ROLL:-buy}_pass
sleep 2; $B "server|TicketStatus"; sleep 1
tail -n +$M $LOG | grep -a "\[S9\] BEAT\|\[S9\] BOOK\|\[Stowaway\]\|walk-up\|Walk-up\|S-0[0-9]\|Mr. Nobody\|Already\|already said\|refus\|Use begin\|Use complete" | grep -av "Bridge\]" | cut -c40-400 | tail -40
