#!/bin/bash
# Stage 11 test 10 and the MissionStart fix check (the natural roll; Docs/PassengerExtras_Plan.md section 4).
# D1: roll forced on, the client goes out on EVA (EvaOut) before In-flight Events: "[Blowout] skipped: someone is
#     outside" by T+25 s. D2: roll on, MissionJump InFlightEvents, then a fresh MissionStart 2 s in (mid phase), then
#     In-flight Events again: the new roll must still give the warning at T+10 s (no "skipped" after the MissionStart).
#     The host watches the door lamp from 12 m (the cabin end of the hold, Y -1612) during the warning. Shots s11_D_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
if [ "${PART:-1}" = "1" ]; then
  ROLL=on bcruise; M=$(mark); echo "D1 MARK $M"
  $B "client|EvaOut"; sleep 2
  $B "server|MissionJump InFlightEvents"; waitlog $M "\[Blowout\] skipped" 40 >/dev/null
  $B "server|OutsideStatus"; sleep 1
  tail -n +$M $LOG | grep -a "\[Blowout\]\|EvaOut\|Phase " | grep -av "Bridge\]\|OutsideStatus: \(Mr\|Mrs\|Bev\|Dr\)" | cut -c30-260 | head -20
  $B "client|EvaIn"; sleep 2
fi
if [ "${PART:-2}" = "2" ] || [ "${PART}" = "1" ]; then
  ROLL=on bcruise; M=$(mark); echo "D2 MARK $M"
  $B "server|MissionJump InFlightEvents"; sleep 2
  ROLL=on bcruise; M2=$(mark); echo "D2 restart MARK $M2"
  py "d.teleport('server',0,-1560,-90); d.teleport('client',-60,-1100,90)"; sleep 1
  py "d.look_at('server',(0,-423,297))"
  $B "server|MissionJump InFlightEvents"; waitlog $M2 "Warning (In-flight" 30 >/dev/null; sleep 0.6; cap11 s11_D_lamp_12m_on; sleep 0.5; cap11 s11_D_lamp_12m_b
  py "d.teleport('client',-60,-520,90); d.look_at('client',(-197,-440,196))"; sleep 1.2; cap11 s11_D_tile_hold
  sleep 4
  tail -n +$M $LOG | grep -a "\[Blowout\]\|Phase \|MissionStart" | grep -av "Bridge\]" | cut -c30-260 | head -30
fi
