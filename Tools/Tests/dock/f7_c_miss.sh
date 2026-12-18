#!/bin/bash
# F7 run C (2P PIE, Lvl_CargoRun): AUTO's misses and the take-over. Nobody at the station; `DockAuto miss` in the approach
# (the plan waits for the back-in), WAVE-OFF + the brake kick toward the rear door + go-around, then `DockAuto miss`
# again (MISSES=2). In the last go-around the client mans the station with Use and takes control mid go-around, then
# backs in clean by keys. Expect strike lamps 1..MISSES on both machines, no refusal, and the late fee only for 2 misses
# (MISSES=1: none). Crate kick: a crate's velocity at the wave-off. FINISH=1 runs on to the payout.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); M0=$M; echo "MARK $M"; N=${MISSES:-2}
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
py "d.teleport('client', 152, -1830, 90)"; sleep 0.5
[ "${SEAT:-0}" = "1" ] && { py "d.teleport('server', -58, -2420, -90)"; sleep 0.5; py "p.use('server','FD_PilotSeat')"; sleep 2; }
toarrive $M 120; echo "ARRIVE $(mark)"
[ "${SEAT:-0}" = "1" ] && { py "f7.gate_at(300)"; waitlog $M "GATEAT" 60 && { py "f7.look_gate('server')"; sleep 0.5; capl f7_c_gate_seated; py "d._lookers.pop('server', None)"; }; }
$B "server|DockAuto miss"; sleep 1
py "f7.track(300, ${TRK:-2.0}, ('server','client'), 'C')"
for K in $(seq 1 $N); do
  waitlog $M "WAVE-OFF at" 120 || break
  W=$(mark); echo "WAVEOFF $K at $W"
  sleep 0.6; ds client; capl f7_c_waveoff_$K
  [ $K -lt $N ] && { sleep 2; $B "server|DockAuto miss"; sleep 1; M=$W; }
done
sleep 4; py "f7.man('client')"; sleep 3; ds client; ds server
py "f7.fly('client', far=${FAR:-1.0}, near=${NEAR:-0.4})"
for R in "2[0-2]" "1[0-2]" "[3-4]"; do waitlog $W "fly: ph BACK_IN r $R\\." 90; capl f7_c_op_r$(echo $R | tr -d '[]-'); py "f7.depot('client','OP'); f7.cap('client','OP')"; done
waitlog $W "LATCHED" 150; echo "LATCHED $(mark)"
waitlog $W "Phase 7/9: Cargo Unload" 15; sleep 1; ds client
dlog $M0 | grep -av "F7T. C " | tail -90
[ "${FINISH:-0}" = "0" ] && exit 0
sleep 1; py "d.teleport('server', 60, -1380, -90); d.teleport('client', -60, -1300, -90)"; sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
capl f7_c_results
since $W "Fee recorded\|LogPayout\|NET\|DOCKING" | grep -av "Bridge\]\|F7T" | cut -c30-300 | tail -20
