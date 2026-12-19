#!/bin/bash
# Stage 14b, the Turnaround (Docs/MixedRuns_Plan.md "14b code, as built"), 2P PIE in Lvl_PassengerRun, MissionStart Mixed.
# Common part: board (4 passengers seated, 3 crates on the hold floor, bags racked), launch, DockNow in Cruise, both
# TurnaroundStatus lines, HUD lines and a shot, the host opens the rear door (latch, then the inside button). Then MODE:
#   1  host unloads the 3 crates, the client unbuckles all (SeatBeltSign off + PaxUnbelt All) and pumps; SIGN with the
#      passengers ashore (phase stays, dock SIGNED, crates hidden on both, post SIGNED); wait past 240 s of Turnaround
#      (no "Late: Turnaround"); horn at T+245, round-up, "All aboard" -> Refuel by itself; Depart; statement on both.
#   2  the same start, the horn 20 s after free time starts, round-up first; SIGN last: Gibby's "Freight signed, folks
#      aboard" line, Refuel.
#   3  with passengers ashore: ShoreClockExpire on the host (fee 200 once, Late back), again (nothing), from the client
#      (host only); then horn, sign, refuel, depart.
#   4  C-01 and C-03 to the pad, C-04 dropped on the berth; only P-04 unbuckled (goes ashore); pump to 100; the host
#      holds the launch key in the Turnaround: reason "Depart with ... ashore", tug 400, C-04 Undelivered, refuel billed,
#      results header "MIXED · GIBBY'S COMBO SAVER x0.85".
#   6  POSTSHOT shots, ShoreClockExpire, sign, SIGNED post shots, round-up (the "after running over" log), depart.
#   5  SPLIT=1: the client unbuckles at T+0 while the host unloads; SPLIT=0: both unload first (3 carries of 15 s), then
#      the unbuckle; then the pump; horn FREE s (35) after free time starts; sign. Logs "Turnaround done after N s".
#      The carries are scripted (15 s each), so the times compare the order of the halves, not real carrying.
# LAG=200 sets Net PktLag=200 / PktLoss=2 just before docking. JOIN=1 reconnects the client after the unbuckle.
# POSTSHOT=1: close shots of the post's CARGO line after the unload.
# Shots to Saved/Shots/Mixed14b as m14b_r<MODE>_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14b
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests
MODE=${MODE:-1}; R=${PREFIX:-m14b_r}$MODE${SPLIT:+s$SPLIT}${LAG:+_lag}${JOIN:+_join}
M=$(mark); echo "MARK $M MODE $MODE SPLIT ${SPLIT:-} LAG ${LAG:-0} JOIN ${JOIN:-0}"
PQ="import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe)"
q() { $B "@py|$PQ; $1" >/dev/null; sleep ${2:-0.6}; }
pd() { $B "@py|import pf_driver as p; $1" >/dev/null; sleep ${2:-0.8}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]" | cut -c12-24,30-330; }
el() { echo "T+$(( $(date +%s) - TS ))"; }
ts() { local m=$(mark); $B "${1:-server}|TurnaroundStatus"; sleep 1.2; echo "  [$1 $(el)] $(tail -n +$m $LOG | grep -a "Turnaround |" | grep -av "Bridge\]" | sed 's/.*Turnaround |/Turnaround |/' | tail -1)"; }
hud() { :; }   # the HUD is canvas-drawn: read the mission line from the shots
post() { local m=$(mark); q "m14probe.look_post('${1:-server}', ${2:-260}, ${3:-0})" 1.5; tail -n +$m $LOG | grep -a "\[M14\] POST" | cut -c48-400; }
fees() { since $1 "Fee recorded" | sed 's/.*Fee recorded: /  fee /; s/ Total fees.*//'; }
roundup() {  # horn by the host, wait for "all aboard"; stragglers are walked back (PaxToShip) after ${1:-75} s
  local h=$(mark); $B "server|ShoreHorn"; echo "HORN $(el)"
  if ! waitlog $h "Shore leave: all aboard" ${1:-75} >/dev/null; then
    echo "NOT ALL BACK by horn+${1:-75} s: $(since $h 'round-up' | tail -1 | cut -c14-200)"; $B "server|PaxToShip All"; waitlog $h "Shore leave: all aboard" 30 >/dev/null
  fi
  echo "ALL ABOARD $(el)"; since $h "all aboard\|round-up\|Turnaround done\|Turnaround:\|Phase 9/10\|Freight signed" | head -8
}
$B "server|EventBlowoutRoll off" "server|NavField off"; sleep 0.3
$B "server|MissionStart Mixed"; sleep 2
since $M "Mission started\|Phases:" | tail -2
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
q "m14probe.place('C-01', -80, -725, 40)"; q "m14probe.place('C-03', -80, -1035, 40)"; q "m14probe.place('C-04', -80, -1335, 40)"
q "m14probe.place('L-01', 102, -840, 45)"; q "m14probe.place('L-02', 102, -900, 45)"; q "m14probe.place('L-03', 102, -960, 45)"; q "m14probe.place('L-04', 102, -880, 120)" 2
q "d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -2000, -90)" 1
$B "server|ReadyToLaunch"; sleep 2; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M "Cruise (untimed" 200 >/dev/null; echo "CRUISE"; $B "server|NavFuel 100"
[ -n "$LAG" ] && { bash $S/net_lag.sh $LAG 2 >/dev/null; echo "LAG $LAG/2"; }
T=$(mark); $B "server|DockNow"; waitlog $T "Turnaround: the shore clock runs" 40 >/dev/null; TS=$(date +%s); echo "TURNAROUND $(mark)"
since $T "Phase 8/10\|Shore leave starts\|shore clock runs\|pump\|Pump" | head -6
sleep 2; ts server; ts client; hud server; hud client
q "d.teleport('server', -20, -560, 90); d.set_view('server', -5, 90); d.teleport('client', 20, -560, 90); d.set_view('client', -5, 90)" 1.5
cap14 ${R}_turn_start
pd "p.go('server','PF_DoorLatch')"; pd "p.use('server','PF_DoorLatch',1.8)" 2.6; pd "p.go('server','PF_DoorButton_Inside')"; pd "p.use('server','PF_DoorButton_Inside',0.2)" 4
echo "DOOR OPEN $(el)"
inside() { q "d._lookers.clear(); d.teleport('server', -20, -560, 90); d.teleport('client', 20, -560, 90)" 1; }
unbuckle() { $B "client|SeatBeltSign off"; sleep 1; $B "client|PaxUnbelt ${1:-All}"; sleep 1; echo "UNBUCKLED ${1:-All} $(el)"; }
unload() { for c in C-01 C-03 C-04; do $B "server|CargoToZone $c"; sleep ${1:-1}; done; echo "UNLOADED $(el)"; }
case "$MODE" in
1|2|3|6) unload 1; unbuckle All ;;
4) $B "server|CargoToZone C-01"; sleep 1; $B "server|CargoToZone C-03"; sleep 1; q "m14probe.place('C-04', -215, 250, 45)" 2; echo "C-04 on the berth"; unbuckle P-04 ;;
5) if [ "${SPLIT:-1}" = "1" ]; then unbuckle All; unload 15 & UPID=$!; else unload 15; unbuckle All; fi ;;   # split: the unload runs alongside
esac
if [ "${POSTSHOT:-0}" = "1" ]; then sleep 2; post server 150 0; post client 150 70; sleep 1; cap14 ${R}_post_cargo_side; q "m14probe.look_post('server', 90, 0); m14probe.look_post('client', 130, 0)" 1.5; cap14 ${R}_post_cargo_headon; inside; fi
F=$(mark); waitlog $T "Shore leave: free time starts" 120 >/dev/null; echo "FREE TIME $(el)"; since $T "free time starts" | tail -1
if [ "${JOIN:-0}" = "1" ]; then
  J=$(mark); $B "client|reconnect"; waitlog $J "Join succeeded" 30 >/dev/null; sleep 8; [ -n "$LAG" ] && bash $S/net_lag.sh $LAG 2 >/dev/null
  $B "@py|import cargo_driver as d; d.install()" >/dev/null; echo "JOINED $(el)"
  ts client; hud client; post client; sleep 1; cap14 ${R}_latejoin_post; inside
fi
$B "client|RefuelFill 100"; sleep 2; since $T "Refuel\b\|tank\|Tank" | grep -av "Fee recorded" | tail -2
sleep 3; ts server; ts client; hud server; hud client
case "$MODE" in
1)
  sleep 15; S1=$(mark); $B "server|SignDelivery"; sleep 3; echo "SIGNED $(el)"
  since $S1 "signed\|Signed\|Phase \|Depot crew\|already\|stopped\|Turnaround" | head -8
  ts server; ts client; hud client
  q "m14probe.state('${R} signed', ['C-'])" 1.5; since $S1 "STATE ${R} signed" | sed -E 's/rem=None rel=(True|False) //g; s/col=[0-9]\/[A-Z_]+ //g' | cut -c14-330
  post server; post client; sleep 0.5; cap14 ${R}_signed_post; inside
  while [ $(( $(date +%s) - TS )) -lt 245 ]; do sleep 5; done
  echo "PAST 240 $(el)"; ts server; hud server; echo "late lines: $(since $T 'Late: Turnaround' | wc -l)"
  roundup 50 ;;
2)
  sleep 20; roundup 75; ts server; ts client
  S1=$(mark); $B "server|SignDelivery"; sleep 4; echo "SIGNED LAST $(el)"
  since $S1 "signed\|Freight signed\|Turnaround done\|Phase 9/10\|Gibby" | head -8 ;;
3)
  sleep 20; X=$(mark); $B "server|ShoreClockExpire"; sleep 2; echo "EXPIRE 1 $(el)"; since $X "ran out\|ran over\|late back\|Late back\|Fee recorded\|Pax" | head -6
  X=$(mark); $B "server|ShoreClockExpire"; sleep 2; echo "EXPIRE 2"; since $X "ran out\|ran over\|already\|Fee recorded\|Pax" | head -4
  X=$(mark); $B "client|ShoreClockExpire"; sleep 2; echo "EXPIRE client"; since $X "ran out\|host\|Host\|refus\|Fee recorded\|Pax" | head -4
  ts server; ts client; hud client; cap14 ${R}_expired
  roundup 75; $B "server|SignDelivery"; sleep 4; since $T "Turnaround done\|Phase 9/10" | tail -2 ;;
4)
  sleep 10; ts server; hud server
  q "d._lookers.clear(); d.teleport('client', 0, -2300, -90); d.teleport('server', -95, -2700, -90)" 1.2   # p.go's stand point for the key is inside the cockpit shell
  K=$(mark); pd "p.use('server','PF_LaunchKey',4.0)" 1.5; cap14 ${R}_key_hold; sleep 5; echo "KEY $(el)"
  since $K "Depart with\|not ready\|Depart\|depart\|tug\|Tug\|Undelivered\|Phase \|Shore leave:\|HUD server" | head -14
  waitlog $K "Run summary built" 30 >/dev/null; since $K "Fee recorded\|Run summary" | sed 's/ Total fees.*//' | head -12 ;;
6)
  sleep 10; X=$(mark); $B "server|ShoreClockExpire"; sleep 2; echo "EXPIRE $(el)"; since $X "ran out\|Fee recorded" | head -3
  S1=$(mark); $B "server|SignDelivery"; sleep 3; echo "SIGNED $(el)"; since $S1 "signed\|stopped" | head -3
  post server 150 0; post client 150 70; sleep 1; cap14 ${R}_post_signed_side; q "m14probe.look_post('server', 90, 0); m14probe.look_post('client', 130, 0)" 1.5; cap14 ${R}_post_signed_headon; inside
  roundup 75; since $T "running over\|shore clock stopped\|Turnaround done" | head -4 ;;
5)
  sleep ${FREE:-35}; roundup 75; [ -n "$UPID" ] && wait $UPID
  $B "server|SignDelivery"; waitlog $T "Turnaround done after" 20 >/dev/null; since $T "Turnaround done after" ;;
esac
if [ "$MODE" != "4" ]; then
  waitlog $T "Phase 9/10: Refuel" 30 >/dev/null && echo "REFUEL $(el)" || echo "NO REFUEL $(el)"; since $T "Turnaround done after\|Phase 9/10" | head -3
  ts server; hud server; hud client
  { [ "$MODE" = "1" ] || [ "$MODE" = "2" ]; } && cap14 ${R}_refuel
  D=$(mark); $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1; $B "server|RefuelFill 100"; sleep 2; $B "server|Depart"; waitlog $D "Run summary built" 40 >/dev/null; sleep 3
  since $D "Run summary built"; fees $T
fi
sleep 2; [ -n "$LAG" ] && bash $S/net_lag.sh 0 0 >/dev/null
stmt server | head -8; echo "--- client"; stmt client | head -8
q "d._lookers.clear()"; cap14 ${R}_results
echo "DONE $(mark)"
