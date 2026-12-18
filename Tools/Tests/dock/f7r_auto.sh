#!/bin/bash
# F7 retest (1d3c3f7), AUTO all the way and clean (DockAuto clean), nobody at the station. The host sits in the pilot
# seat (the gate shot at 300 m), the client stands 2 m from the station (the feed at 35 m and 8 m, the monitor powering
# down after the latch, no station prompt after it). Logs: the gate speed and time from Arrival, the crates while AUTO
# brakes, the sounds (stat SoundWaves on the client). FINISH=1 runs on to the payout (the clean AUTO NET).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); M0=$M; echo "MARK $M"; T=${TAG:-r}
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
py "d.teleport('server', -58, -2420, -90)"; sleep 0.5; py "p.use('server','FD_PilotSeat')"; sleep 2
py "d.teleport('client', 152, -1830, 90)"; sleep 0.5; py "d.look_at('client', (152,-1644,190), keep=True)"
toarrive $M 120; echo "ARRIVE $(mark)"
$B "server|DockAuto ${OUTCOME:-clean}"; py "f7.crate_watch(30, 1.0, 'AP'); f7.gate_at(300)"
waitlog $M "GATEAT" 40 && { py "f7.look_gate('server')"; sleep 0.5; capl f7${T}_gate_seated; py "d._lookers.pop('server', None)"; }
waitlog $M "Gate crossed" 40; since $M "Gate crossed\|re-plan\|replan\|moved out\|Approach:" | grep -a "\[Dock\]" | cut -c40-300
waitlog $M "Phase Turnaround -> BackIn" 40; sleep 0.6
py "f7.feed_test('client','${T}_r35')"; ds client
py "f7.range_at(8.0, 'client')"
waitlog $M "AUTO attempt from" 30; sleep 2; capl f7${T}_auto_backin
waitlog $M "RANGEAT 8" 60; py "f7.feed_test('client','${T}_r08')"; capl f7${T}_r08
waitlog $M "Docking: LATCHED at T+" 60; L=$(mark); echo "LATCHED $L"; snd client latch; snd server latch; capl f7${T}_latch_sounds
for s in 1 2 3 4 5 6; do echo "MON +${s}s: $(ds client 2>&1 | grep -ao 'monitor [a-z, ]*' | head -1)"; sleep 0.75; done
waitlog $L "Phase 7/9: Cargo Unload" 15; sleep 2.5; ds client; capl f7${T}_after_latch
dlog $M0 | grep -av "F7T. .* CW\|F7T. AP\|CRATES" | head -100
since $M0 "CRATES AP" | cut -c50-300 | head -30
[ "${FINISH:-1}" = "0" ] && exit 0
sleep 1; py "d.teleport('server', 60, -1380, -90); d.teleport('client', -60, -1300, -90)"; sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
capl f7${T}_results
since $M0 "Fee recorded\|LogPayout\|Go-around hook\|Leg ended\|behind" | grep -av "Bridge\]\|F7T" | cut -c30-300 | tail -20
