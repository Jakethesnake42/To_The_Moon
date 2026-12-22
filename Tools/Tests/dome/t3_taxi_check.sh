#!/bin/bash
# 17de4a0 checks in 2P PIE at lag (Lvl_PassengerRun or Lvl_CargoRun): one passenger run from Gibby Field.
#  1. The taxi stray hold: MissionJump Launch starts the taxi; the host takes the yoke (NavInput, AUTO off), drives on
#     and swings away until 65+ m off the line, then lets go with the lever still open. She must stop and stay stopped
#     (one "nobody steering far off the line" line, no "lets go" flapping) for 30 s. Then AUTO on: rejoin, takeoff.
#  2. The Check burn: AUTO off at full throttle for the whole Boarding-pass Check (NavInput 0 0 0 1 held); the fuel at
#     the Check's start and at Cruise (physics-netcode expects about 14 points used). Then AUTO on to the depot.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dome/t2_lib.sh
loadt2
tx() { $B "server|ttm.Taxi"; sleep 0.6; tail -n +$1 $LOG | grep -a "ttm.Taxi .*Taxi server: [0-9.-]* m along" | tail -1 | sed 's/.*Taxi server: //' | cut -c1-120; }
cross() { tail -n +$1 $LOG | grep -a "ttm.Taxi .*Taxi server: [0-9.-]* m along" | tail -1 | sed 's/.*m along, \([-+0-9.]*\) m across.*/\1/'; }
M=$(mark); echo "MARK $M"
$B "server|NavField off"; sleep 0.3; $B "server|MissionStart Passenger"; sleep 2
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1
t "d._lookers.clear(); d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
t "d.teleport('server', 55, -2660, -90); d.set_view('server', 2, -92)" 0.8
t "d.teleport('client', 60, -1300, -90)" 0.6
$B "server|MissionJump Launch"
waitlog $M "Taxi starts" 30 >/dev/null; sleep 2; echo "TAXI $(mark)"
$B "server|NavAuto off"; sleep 0.5; $B "server|NavInput 0 0 0 0.4"
S=$(mark); for i in $(seq 1 12); do sleep 2; echo "drive $(tx $S)"; done
$B "server|NavInput 0 0 0.5 0.4"; sleep 3
$B "server|NavInput 0 0 0 0.4"
for i in $(seq 1 30); do sleep 2; c=$(cross $S); echo "away $(tx $S)"; python -c "import sys; sys.exit(0 if abs(float('$c' or 0))>65 else 1)" 2>/dev/null && break; done
H=$(mark); echo "LETGO $H"; $B "server|NavInput off"; capt t3_stray_letgo
for i in $(seq 1 10); do sleep 3; echo "hands off $(tx $H)"; done
capt t3_stray_held
echo "== stray lines"; tail -n +$S $LOG | grep -a "\[Nav\] Taxi\|stray\|Stray" | grep -av "ttm.Taxi\|Bridge" | cut -c12-24,30-260 | head -20
$B "server|NavAuto on"; A=$(mark)
waitlog $A "Phase 4/10" 240 >/dev/null; C=$(mark); echo "CHECK $C"; $B "server|NavFuel"; sleep 0.3
$B "server|NavAuto off"; sleep 0.3; $B "server|NavInput 0 0 0 1"
waitlog $C "Phase 5/10" 120 >/dev/null; $B "server|NavFuel"; sleep 0.5; $B "server|NavInput off"; sleep 0.3; $B "server|NavAuto on"
echo "== check"; tail -n +$A $LOG | grep -a "Phase [0-9]*/10\|NavFuel\|OUT OF FUEL\|holding yoke\|AUTO \(on\|off\)\|\[Nav\] Taxi: AUTO\|takeoff\|LIFT" | grep -av "Bridge\]" | cut -c12-24,30-260 | head -30
echo "DONE $(mark)"
