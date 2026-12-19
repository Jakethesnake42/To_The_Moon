#!/bin/bash
# Stage 9 test 4 (Docs/PassengerExtras_Plan.md section 6, rescuing a lever victim; no-farming rules 1 and 3): a fresh run
# in Cruise. The client suits up and clips on at D-ring 1 in the hold. P-01 (Mrs. Ploom, a paying passenger) is stood up
# and placed in the hold (debug move; the seat belt sign off first, or she sits straight back down); the host seals the inner door from the cabin and pulls the lever for real. P-01 goes
# out (fare refunded, penalty pending); the suited, clipped client stays. The client walks out of the open rear door,
# puffs to P-01 (shot s9_hat_bubble when close: her hat on the bubble), grabs her and self-reels in (R held). Expect the
# penalty settled at 150 (rescued), the refund, her spacewalk report and no rescue bonus. PayoutStatus at the end.
# RESCUE=ring rescues her with the ring test commands instead (the scripted puff-walk does not reliably leave the hold).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_lib.sh
M=$(mark); echo "MARK $M"
[ "${FRESH:-1}" = "1" ] && bcruise >/dev/null
$B "client|EvaSuit on"; sleep 1.2; py "d._lookers.clear(); d.teleport('client',-60,-520,90)"; sleep 1.2; py "s11.hold('client','EVA_DRing_1',1.3)"; sleep 2.2
$B "server|SeatBeltSign off"; sleep 0.5; $B "server|PaxUnbelt P-01"; sleep 0.8; $B "server|PaxStand P-01"; sleep 1.5
py "px.place('P-01', 40, -600, 125, 90)"; sleep 0.5
py "d.teleport('server', 0, -1730, 90)"; sleep 0.6; py "p.use('server','EVA_Wheel_Hold', 2.4)"; sleep 3.4
py "d._lookers.clear(); d.teleport('server', 110, -1745, 90)"; sleep 1; py "d.look_at('server', (86,-1647,282), True)"; sleep 0.8
L=$(mark); py "f5.press('server','E',2.4,0.25)"; waitlog $L "Express Disembarkation lever by" 6 >/dev/null; echo "PULLED"
waitlog $L "jettisoned" 8 >/dev/null; $B "server|RingTimer 120"; sleep 2.5; py "s9.hats('P01OUT')"
if [ "${RESCUE:-walk}" = "ring" ]; then
  # RESCUE=ring: the ring test commands from the door (the name filter "Ploom" matches nobody; "pax" works)
  R=$(mark); $B "server|ttm.Ring.ThrowAt pax"; sleep 2; $B "server|ttm.Ring.Reel on"; waitlog $R "rescued\|Rescued" 50 >/dev/null; sleep 1; $B "server|ttm.Ring.Reel off"; sleep 3
else
# out of the door (RingTimer 120 gives the spacewalker time), float to P-01 (at least one puff), grab, self-reel
py "d.walk('client',-20,-330,look='forward',timeout=4)"; sleep 2.0
shot=0
for i in $(seq 1 ${PUFFS:-20}); do
  py "c=px.pos('server','P-01'); d.look_at('client',(c.x,c.y,c.z+20))"; sleep 0.2
  py "s11.log('GAP %.0f' % (d.server_pawn('client').get_actor_location() - px.pos('server','P-01')).length())"; sleep 0.4
  G=$(tail -50 $LOG | grep -a "\[S11\] GAP" | tail -1 | grep -o "GAP [0-9]*" | awk '{print $2}')
  echo "gap $G"
  [ -n "$G" ] && [ "$G" -lt 450 ] && [ $shot = 0 ] && { py "c=px.pos('client','P-01'); d.look_at('client',(c.x,c.y,c.z+40))"; sleep 0.4; cap9 s9_hat_bubble; shot=1; }
  [ -n "$G" ] && [ "$G" -lt 230 ] && [ $i -gt 1 ] && break
  py "d.key('client','SpaceBar',0.12)"; sleep 1.5
done
py "c=px.pos('client','P-01'); d.look_at('client',(c.x,c.y,c.z+10))"; sleep 0.3; py "d.key('client','LeftMouseButton',0.15)"; sleep 1.5
R=$(mark); echo "REEL $R"; py "d.key('client','R',${REEL:-22})"; waitlog $R "rescued\|Rescued" $(( ${REEL:-22} + 4 )) >/dev/null || {
  echo "SELF-REEL did not rescue her: ring fallback"; $B "server|ttm.Ring.ThrowAt Ploom"; sleep 2; $B "server|ttm.Ring.Reel on"; waitlog $R "rescued\|Rescued" 40 >/dev/null; $B "server|ttm.Ring.Reel off"; }; sleep 3
fi
$B "server|OutsideStatus" "server|AirlockStatus" "server|PayoutStatus"; sleep 1.5
tail -n +$M $LOG | grep -a "\[Ring\]\|HAT P01OUT\|\[Lever\]\|Fee recorded\|refund\|Refund\|enalty\|rescued\|Rescued\|report\|Report\|bonus\|Bonus\|ADRIFT\|auto cycle\|EvaLeverStatus\|OutsideStatus: \(Blowout\|Mrs\)\|PayoutStatus" | grep -av "Bridge\]\|OutsideStatus: Roll" | cut -c40-330
