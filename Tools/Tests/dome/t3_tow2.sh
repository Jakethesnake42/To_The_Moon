#!/bin/bash
# 560c91f tow check (Lvl_CargoRun or Lvl_PassengerRun, 2P PIE at lag): like t3_tow.sh, but nobody is seated: the host
# and the client both stand at the docking station. After NavFuel 0 in the approach, at the takeover, the turnaround and
# the back-in: DockStatus on both machines (the station's control: TUG HAS CONTROL), shots of the station (prompt "The
# tug has her. Hands off"), and E on DK_DockingStation by each (expect "Use begin ... refused: [Ship] The tug has her").
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dome/t2_lib.sh
loadt2
RUN=${RUN:-Cargo}
M=$(mark); echo "MARK $M"
$B "server|NavField off"; sleep 0.3; $B "server|MissionStart $RUN"; sleep 2
[ "$RUN" = "Cargo" ] && { $B "server|CargoToHold All"; sleep 1.5; } || { $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1; }
t "d._lookers.clear(); d.teleport('client', 152, -1830, 90); d.teleport('server', 60, -1830, 90)" 0.6
t "d.look_at('client', (152, -1644, 190), keep=True); d.look_at('server', (152, -1644, 190), keep=True)" 0.5
$B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
L=$(mark); $B "server|LaunchNow"
waitlog $L "Arrival distance reached" 400 >/dev/null; echo "ARRIVE $(mark)"; $B "server|DockAuto clean"
waitlog $L "Arrival (Docking)" 90 >/dev/null; sleep 1; echo "APPROACH $(mark)"
$B "server|NavFuel 0"; sleep 0.5
check() {  # $1 tag
  local m=$(mark); $B "server|DockStatus"; sleep 0.6; $B "client|DockStatus"; sleep 0.8
  echo "== $1 DockStatus"; tail -n +$m $LOG | grep -av "Bridge\]" | grep -a -i "control\|phase\|tug" | cut -c40-260 | head -8
  t "d.look_at('client', (152, -1644, 190), keep=True); d.look_at('server', (152, -1644, 190), keep=True)" 0.6
  capt t3_tow2_$1
  m=$(mark); t "p.use('client', 'DK_DockingStation')" 1.2; t "p.use('server', 'DK_DockingStation')" 1.5
  echo "== $1 E"; tail -n +$m $LOG | grep -a "Use begin\|refused\|Hands off\|took the docking\|mans\|Use complete" | grep -av "Bridge\]" | cut -c40-260 | head -6
}
waitlog $L "OUT OF FUEL in the approach" 60 >/dev/null; sleep 3; check takeover
waitlog $L "Phase Approach -> Turnaround" 300 >/dev/null; sleep 2; check turnaround
waitlog $L "Phase Turnaround -> BackIn" 120 >/dev/null; sleep 4; check backin
waitlog $L "Docking: LATCHED" 300 >/dev/null; echo "LATCHED $(mark)"; sleep 1; capt t3_tow2_latched
echo "== log"; tail -n +$M $LOG | grep -a "\[Dock\] \(Control\|OUT OF\|LATCHED\|Phase\)\|Fee recorded\|tug is coming" | grep -av "Bridge\]" | cut -c12-24,30-240 | head -20
echo "DONE $(mark)"
