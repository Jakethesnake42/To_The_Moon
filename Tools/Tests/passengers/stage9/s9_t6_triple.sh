#!/bin/bash
# Stage 9 test 6 (Docs/PassengerExtras_Plan.md section 6, no-farming rules 2 and 4) plus test 7's "door already open":
# a fresh run, a refuser (s9_t2_refuse.sh's setup: offer refused, led into the hold, sulks, the client seals) jettisoned
# three times. Pull 1 is a real 2.4 s pull by the host; then a real pull on the open hold ("The hold is already open to
# space."). Each time it is reeled back in with the ring test commands (ttm.Ring.ThrowAt Nobody, ttm.Ring.Reel on), the
# hold cycles itself in, and pulls 2 and 3 use AirlockLever (skips the hold and the gauge). Expect one bounty (200) and
# fees 100, 250, 500. Takes about 4 minutes: run it in the background.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_lib.sh
M=$(mark); echo "MARK $M"
# setup and pull 1: test 2 without its 45 s wait for the cycle-in
NOWAIT=1 bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_t2_refuse.sh > /dev/null 2>&1
L=$M
for n in 1 2 3; do
  if [ $n -gt 1 ]; then
    $B "server|AirlockStatus"; sleep 0.5
    L=$(mark); $B "server|AirlockLever"; waitlog $L "Express Disembarkation lever by" 8 >/dev/null; echo "PULL $n fired"
  fi
  if [ $n = 1 ]; then
    # test 7: a real pull while the hold is open to space
    py "d._lookers.clear(); d.teleport('server', 110, -1745, 90)"; sleep 1; py "d.look_at('server', (86,-1647,282), True)"; sleep 0.8
    R=$(mark); py "f5.press('server','E',2.4,0.25)"; sleep 3; tail -n +$R $LOG | grep -a "refused" | grep -av Bridge | cut -c40-200
  fi
  waitlog $L "jettisoned" 10 >/dev/null || { echo "NOBODY JETTISONED in pull $n: stop"; break; }; sleep 2
  [ $n = 3 ] && break
  # reel it back in, then wait for the hold to cycle itself in and the lever to come back up
  W=$(mark); $B "server|ttm.Ring.ThrowAt Nobody"; sleep 2; $B "server|ttm.Ring.Reel on"
  waitlog $W "rescued\|back aboard\|Rescued" 40 >/dev/null; echo "REELED $n"; sleep 1; $B "server|ttm.Ring.Reel off"
  waitlog $W "Lever auto cycle in" 40 >/dev/null; waitlog $W "lever back up" 15 >/dev/null; echo "CYCLED IN $n"; sleep 1
done
sleep 3; $B "server|AirlockStatus" "server|TicketStatus" "server|PayoutStatus"; sleep 1.5
tail -n +$M $LOG | grep -a "\[Lever\]\|Fee recorded\|refused\|\[Ring\]\|rescued\|Rescued\|auto cycle\|back up\|EvaLeverStatus\|TicketStatus:.*S-0\|ounty\|echarge\|Payout.*\(Bonus\|Fee\|Airlock\|stowaway\|Stowaway\)" | grep -av "Bridge\]" | cut -c40-300
