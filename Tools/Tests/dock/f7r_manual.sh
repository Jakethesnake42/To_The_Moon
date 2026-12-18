#!/bin/bash
# F7 retest (1d3c3f7), a clean manual dock by the client operator. AUTO flies the approach. The host stands at the
# pedestal framing the cockpit DOCKING STN lamp (LIT only while YOU HAVE CONTROL). At the back-in start the client keeps
# the lever at HOLD for 6 s (closing must read 0.00, no creep), then backs in with the keys (f7.fly). The feed and the
# operator's view mid back-in; the monitors power down about 4 s after LATCHED; no station prompt after the latch.
# PODR=1: ThrusterRight Holed at the arrival (hands-off drift for 8 s instead of the HOLD check). FINISH=1: the payout.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); M0=$M; echo "MARK $M"; T=${TAG:-m}
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
py "f7.man('client')"; sleep 3; ds client
py "q=f7.lamp('pos'); d.teleport('server', q.x, q.y+100, -90); d.look_at('server', (q.x, q.y, q.z), keep=True)"
toarrive $M 120; echo "ARRIVE $(mark)"
[ "${PODR:-0}" = "1" ] && { $B "server|ShipDamage ThrusterRight Holed"; sleep 0.3; }
waitlog $M "Phase Turnaround -> BackIn" 60; K0=$(mark); snd client handoff; snd server handoff
py "f7.track(${HOLDS:-6}, 0.5, ('server','client'), 'H')"; ds server; capl f7${T}_lamp_lit
sleep ${HOLDS:-6}; since $K0 "F7T. H " | cut -c50-240
py "f7.range_at(30.0, 'client'); f7.range_at(15.0, 'client'); f7.range_at(8.0, 'client')"
py "f7.fly('client', far=${FAR:-1.0}, near=${NEAR:-0.4})"; sleep 4; snd client beep; snd server beep
waitlog $K0 "RANGEAT 30" 90; py "f7.feed_test('client','${T}_r30')"
waitlog $K0 "RANGEAT 15" 90; py "f7.feed_test('client','${T}_r15'); f7.lead('client','r15')"; capl f7${T}_operator_r15
waitlog $K0 "RANGEAT 8" 90; py "f7.feed_test('client','${T}_r08')"; capl f7${T}_operator_r08
waitlog $K0 "LATCHED" 120; L=$(mark); echo "LATCHED $L"; snd client latch; snd server latch
sleep 1; ds client; ds server
sleep 4.5; ds client; capl f7${T}_after_latch
dlog $M0 | grep -av "F7T. H \|fly: ph" | tail -60
[ "${FINISH:-1}" = "0" ] && exit 0
py "d._lookers.pop('server', None)"
sleep 1; py "d.teleport('server', 60, -1380, -90); d.teleport('client', -60, -1300, -90)"; sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
capl f7${T}_results
since $M0 "Fee recorded\|LogPayout\|Go-around hook\|Leg ended\|behind" | grep -av "Bridge\]\|F7T" | cut -c30-300 | tail -20
