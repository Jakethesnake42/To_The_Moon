#!/bin/bash
# F7a thruster pull (F7a.3, F7a.9 tests 1-4). One fresh cargo Cruise per MODE (the leg is only 45 s with no field):
#   handsoff  AUTO off and level, then ThrusterLeft ${STATE:-Broken}: time to the lane wall, yaw rate (server NavInput)
#   hold      AUTO off, ThrusterLeft Broken, the yoke held ${LEVEL:-0.35} right (NavInput 0 LEVEL/2 LEVEL): yaw, bank, lane,
#             the cart and cups; then full right 4 s, level 3 s, full left 4 s (the turn away is weaker)
#   both      AUTO off: full right 4 s undamaged; level; both pods Broken: hands off 4 s (no pull), full right 4 s
#   fix       the CLIENT sits in the pilot seat, AUTO off, ThrusterLeft Broken, holds ${LEVEL:-0.35} right with D (key
#             PWM) for 8 s; then ShipDamage ThrusterLeft Fixed mid-hold: the pull ends, the swing, bang, PA, lamp out
#   dented    as handsoff with Dented (amber lamp, half the pull)
# Tracks the server (and the client for fix) every 0.25 s.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source flight/f7a_lib.sh
MODE=${MODE:-handsoff}; T=${TAG:-p}; LV=${LEVEL:-0.35}; HY=$(python -c "print($LV/2)")
loadf7a; M=$(mark); M0=$M; echo "MARK $M MODE=$MODE"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.3
FIELD=off lcruise
py "f7a.events('server'); f7a.events('client'); f7a.loose_start()"
if [ "$MODE" = "fix" ]; then
  py "f7a.seat('client')"; sleep 2.5
  $B "server|NavAuto off"; sleep 1.5
else
  $B "server|NavAuto off" "server|NavInput 0 0 0 0.5"; sleep 1.5
fi
py "f7a.fd('server','lvl'); f7a.lamps('server','pre')"
case $MODE in
handsoff|dented)
  ST=${STATE:-Broken}; [ "$MODE" = "dented" ] && ST=Dented
  $B "server|ShipDamage ThrusterLeft $ST"; py "f7a.wall_watch('server','$T'); f7a.track(14, 0.25, ('server',), '$T')"
  sleep 1.5; py "f7a.lamps('server','$T'); f7a.lamps('client','$T')"; nfd
  sleep 12.5; py "f7a.loose('$T')";;
hold)
  $B "server|NavInput 0 $HY $LV 0.5"; sleep 1
  $B "server|ShipDamage ThrusterLeft Broken"; py "f7a.track(16, 0.5, ('server',), '${T}H'); f7a.loose_watch(16, 4, '${T}H')"
  sleep 16; py "f7a.loose('${T}H')"
  $B "server|NavInput 0 0.5 1 0.5"; py "f7a.track(4, 0.25, ('server',), '${T}R')"; sleep 4
  $B "server|NavInput 0 $HY $LV 0.5"; sleep 3
  $B "server|NavInput 0 -0.5 -1 0.5"; py "f7a.track(4, 0.25, ('server',), '${T}L')"; sleep 4
  $B "server|NavInput 0 $HY $LV 0.5"; sleep 1;;
both)
  $B "server|NavInput 0 0.5 1 0.5"; py "f7a.track(4, 0.25, ('server',), '${T}R0')"; sleep 4
  $B "server|NavInput 0 0 0 0.5"; sleep 4
  $B "server|ShipDamage ThrusterLeft Broken" "server|ShipDamage ThrusterRight Broken"; sleep 0.5; nfd
  py "f7a.track(4, 0.25, ('server',), '${T}N')"; sleep 4
  $B "server|NavInput 0 0.5 1 0.5"; py "f7a.track(4, 0.25, ('server',), '${T}R2')"; sleep 4
  $B "server|NavInput 0 0 0 0.5"; py "f7a.lamps('server','both')"; sleep 1;;
fix)
  $B "server|ShipDamage ThrusterLeft Broken"; py "f7a.hold('client', $LV, 20); f7a.track(20, 0.25, ('server','client'), '${T}F')"
  sleep 7; capl f7a${T}_pull_lean; ns client | grep -ai "thruster\|pull" | head -3
  sleep 1; R=$(mark); $B "server|ShipDamage ThrusterLeft Fixed"; py "f7a.track(4, 0.1, ('server','client'), '${T}X')"
  sleep 1.2; py "f7a.lamps('server','fixed'); f7a.lamps('client','fixed')"; snd client relight; snd server relight
  sleep 3; py "f7a.release('client')"; capl f7a${T}_after_fix
  since $R "PA\]\|back online\|relight\|EVENT" | grep -av "Bridge\]" | cut -c30-300 | head;;
esac
py "f7a.evcount('$MODE')"; sleep 0.5
since $M0 "\[FlyDamage\]\|WALLWATCH\|LAMPS\|EVCOUNT\|LOOSE\|HOLD\|NavFlyDamage" | grep -av "Bridge\]" | cut -c30-330 | head -40
