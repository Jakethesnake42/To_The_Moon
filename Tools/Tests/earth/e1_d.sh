#!/bin/bash
# Earth launch E1 check D (2P PIE on Lvl_CargoRun already running): D1 LaunchNow from Pre-flight Checks skips the taxi
# and takes off at once; D2 MissionNext 10 s into the AUTO taxi takes off with no shake. Env ONLY=1|2.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source blowout/s11_lib.sh >/dev/null 2>&1
Q="import pf_driver as p, cargo_driver as d"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]\|Cmd:" | cut -c12-24,30-330; }
PAT="Phase \|Taxi\|taxi\|Off-block\|off-block\|shake\|Shake\|Exterior: \|Launch sequence:\|Liftoff\|liftoff\|LaunchNow\|Ascent\|skip\|Skip\|Fee recorded\|refused\|Refused"
prep() {
  $B "server|MissionStart Cargo"; sleep 1.5
  q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
  $B "server|CargoToHold All"; sleep 1.5
  $B "server|ReadyToLaunch"; sleep 2
  $B "server|PreflightAllDone"; sleep 1.5
  $B "server|CheckSign All"; sleep 1
}
if [ "${ONLY:-1}" != 2 ]; then
  echo "== D1 LaunchNow from Pre-flight"
  prep; M=$(mark)
  $B "server|LaunchNow"; sleep 4
  $B "server|LaunchStatus" "server|ttm.Taxi status"; sleep 1
  waitlog $M "Phase.*Cruise" 30 >/dev/null; sleep 0.5
  since $M "$PAT" | head -30
fi
if [ "${ONLY:-2}" != 1 ]; then
  echo "== D2 MissionNext during the taxi"
  prep
  q "d.teleport('server', 0, -2300, -90)" 0.6
  q "d.teleport('server', -95, -2700, -90)" 0.8
  q "p.aim('server','PF_LaunchKey')" 1.2
  M=$(mark)
  q "p.use('server','PF_LaunchKey',4.0)" 0.3
  waitlog $M "Off-block\|off-block" 15 >/dev/null; sleep 10
  $B "server|ttm.Taxi status"; sleep 0.5
  N=$(mark); $B "server|MissionNext"; sleep 4
  $B "server|LaunchStatus" "server|ttm.Taxi status" "server|MissionStatus"; sleep 1.5
  since $M "$PAT" | head -40
  echo "-- after MissionNext:"; since $N "shake\|Shake" | head
fi
echo "DONE $(mark)"
