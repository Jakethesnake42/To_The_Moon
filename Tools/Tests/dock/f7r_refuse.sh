#!/bin/bash
# F7 retest: the refusal locks the station. MODE=goaround: nobody mans it, AUTO misses once, DockRefuse in the go-around,
# then `ttm.Dock operator 1` and the client tries Use on the station: both refused; the ship holds at 35 m and never
# latches; no "Take the docking controls" prompt; both monitors dark; the results line "after 1 wave-off"; the PA fits the
# run (RUN=Passenger). MODE=backin: the client mans it, DockRefuse in the back-in, then the same two take-over tries.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); M0=$M; echo "MARK $M MODE=$MODE RUN=${RUN:-Cargo}"; T=${TAG:-rf}
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
if [ "$MODE" = "backin" ]; then py "f7.man('client')"; sleep 3; else py "d.teleport('client', 152, -1830, 90)"; sleep 0.5; py "d.look_at('client', (152,-1644,190), keep=True)"; fi
toarrive $M 120; echo "ARRIVE $(mark)"
if [ "$MODE" = "backin" ]; then
  waitlog $M "Phase Turnaround -> BackIn" 60; sleep 4
else
  $B "server|DockAuto miss"; waitlog $M "WAVE-OFF at" 120; snd client waveoff; snd server waveoff; sleep 1
fi
R=$(mark); $B "server|DockRefuse"; sleep 0.5
py "f7.track(5, 0.5, ('server',), 'RF'); f7.force_latch('after-refuse')"
$B "server|ttm.Dock operator 1"; sleep 0.3
[ "$MODE" = "backin" ] && { py "f7.step_away('client')"; sleep 0.8; py "d.teleport('client', 152, -1760, 90); d.look_at('client', (152,-1644,190), keep=True)"; sleep 0.5; }
capl f7${T}_closed
py "p.use('client','DK_DockingStation')"; sleep 0.8
ds client; ds server
waitlog $M0 "Phase.*Payout" 20; sleep 2; ds client
capl f7${T}_results
since $R "operator\|Operator\|refus\|Refus\|LATCHED\|FORCELATCH\|F7T. RF\|Use begin\|Use complete\|Use denied\|cannot\|PA\]\|Results line\|Fee recorded\|LogPayout\|TOWED" | grep -av "Bridge\]" | awk '!s[$0]++' | cut -c30-280 | head -60
