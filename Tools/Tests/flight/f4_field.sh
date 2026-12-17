#!/bin/bash
# F4 field run on AUTO: NavField on seed <seed>, clean cargo/passenger run, client seated (AUTO), watcher on lamps/klaxon,
# captures at field entry (PA subtitle), first COLLISION, mid-core; rocks compare; NavFieldStatus both; payout.
# Usage: f4_field.sh <seed> <tag> [Cargo|Passenger] [nocap]
cd $(dirname $0); source f4_lib.sh
SEED=${1:-42}; T=${2:-F1}; RUN=${3:-Cargo}; NOCAP=$4
M=$(mark); echo "MARK $M"
loadf4
$B "server|NavField on seed $SEED"; sleep 0.5
$B "server|MissionStart $RUN"; sleep 1.5
py "d.teleport('server',60,-1380,-90)"; sleep 1
if [ "$RUN" = "Passenger" ]; then $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; fi
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
$B "server|LaunchNow"
waitlog $M "Cruise leg" 60
py "d.set_view('client', -4.0, -90.0); d.look_at('server', (44.0, -1546.0, 124.0)); f4.watch(130, '$T')"
waitlog $M "\[PA\] GIBBY" 60; sleep 0.8
M2=$(mark)
[ -z "$NOCAP" ] && cap4 ${T}_pa_subtitle
py "f4.rocks('${T}_a')"
waitlog $M2 "\[F4\] W $T .* client .*klaxon PLAY" 40 && { [ -z "$NOCAP" ] && cap4 ${T}_collision; }
sleep 3; py "f4.rocks('${T}_b'); f4.state('${T}_b')"; $B "server|NavFieldStatus server" "client|NavFieldStatus"
waitlog $M "\-> passed" 120
$B "server|NavFieldStatus server" "client|NavFieldStatus" "server|ShipDamageStatus"
waitlog $M "Arrival distance reached" 120
waitlog $M "Phase.*Unload" 60; sleep 1
if [ "$RUN" = "Cargo" ]; then
  $B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
  $B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
fi
$B "server|PayoutStatus"; sleep 2
echo "=== log"; since $M "\[Field\]\|Cruise leg\|Cruise with\|Arrival distance\|Fee recorded\|LogPayout\|hazard\|Late arrival\|AUTO recovery\|\[F4\] ROCKS\|\[F4\] SUMMARY\|\[F4\] STATE\|\[Damage\]\|Zone " | cut -c30-330
