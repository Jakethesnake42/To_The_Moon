#!/bin/bash
# Stage 14b round, physics-netcode lever-burst checks (2P PIE), built on passengers/stage9/s9_t3_mixed.sh: a run launched
# by hand, the first crate strapped (PreflightAllDone), the second moved to the hold after the strapping (loose), the
# client seals the inner door and the host pulls the Express Disembarkation lever in Cruise.
#   RUN=Mixed|Cargo   STRAP=<id> LOOSE=<id> (default: the first two crate ids of the manifest)
#   NEAR=<id>         also CargoToHold that crate and place it by the inner door (-80,-1500,40) (check b)
#   UNCLAMP=1         the host unclamps the hold cart at PF_CartBay in Cruise before the pull (check c)
#   WATCH=<id>        the crate s9.cwatch follows (default LOOSE)
#   BAGS=1            (b08caf3) L-01..L-03 in the luggage rack, L-04 on the hold floor at FLOORBAG (default -40 -1150 40);
#                     racked bags are checked on both machines 10 s after the pull
#   PLACE="<id> x y z" (or <id>_x_y_z)  move a manifest item there once in Cruise (after the launch shift)
#   ACTION=lever|event|pop  what vents the hold: the lever (default), EventBlowout, or DoorPop (the rear door pops)
#   INTERLOCK=1       leave the inner door open (the faulty interlock: the whole ship); default: the client seals it
# Prints the Draft/Pull/Lost lines, CWATCH summary, ITEM POST lines.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_lib.sh >/dev/null 2>&1
M=$(mark); echo "MARK $M"
$B "server|EventBlowoutRoll off" "server|NavField off"; sleep 0.3
$B "server|MissionStart ${RUN:-Mixed}"; sleep 1.5
py "d.teleport('server',60,-2100,-90); d.teleport('client',-60,-1000,90)"; sleep 1
I=$(mark); $B "server|ManifestStatus"; sleep 1
IDS=$(tail -n +$I $LOG | grep -ao "C-0[0-9]" | sort -u | head -2 | tr '\n' ' '); C1=$(echo $IDS | cut -d' ' -f1); C2=$(echo $IDS | cut -d' ' -f2)
C1=${STRAP:-$C1}; C2=${LOOSE:-$C2}; W=${WATCH:-$C2}
echo "CRATES strapped $C1, loose $C2${NEAR:+, near the inner door $NEAR}${UNCLAMP:+, cart unclamped}"
$B "server|CargoToHold $C1"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5
$B "server|CargoToHold $C2"; sleep 1.5
if [ -n "$NEAR" ]; then $B "server|CargoToHold $NEAR"; sleep 1.5; $B "@py|import importlib, m14probe; importlib.reload(m14probe); m14probe.place('$NEAR', -80, -1500, 40)"; sleep 1.5; fi
if [ "${BAGS:-0}" = "1" ]; then FB=(${FLOORBAG:--40 -1150 40}); PB="import importlib, m14probe; importlib.reload(m14probe)"
  for b in "L-01 102 -840 45" "L-02 102 -900 45" "L-03 102 -960 45" "L-04 ${FB[0]} ${FB[1]} ${FB[2]}"; do set -- $b; $B "@py|$PB; m14probe.place('$1', $2, $3, $4)"; sleep 0.6; done; sleep 2; fi
$B "server|ReadyToLaunch"; sleep 2
$B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M "Cruise (untimed" 200 >/dev/null; echo "CRUISE"; $B "server|NavFuel 100"; sleep 1
if [ -n "$PLACE" ]; then set -- ${PLACE//_/ }; $B "@py|import importlib, m14probe; importlib.reload(m14probe); m14probe.place('$1', $2, $3, $4)"; sleep 2; echo "PLACED $PLACE"; fi   # PLACE="<id> x y z": moved after launch
if [ "${UNCLAMP:-0}" = "1" ]; then py "d.stop('server'); p.go('server','PF_CartBay')"; sleep 1.2; py "p.use('server','PF_CartBay',1.4)"; sleep 2.5; fi
py "s9.items('PRE')"; sleep 0.5
if [ "${INTERLOCK:-0}" != "1" ]; then py "d.teleport('client', 0, -1730, 90)"; sleep 0.6; py "p.use('client','EVA_Wheel_Hold', 2.4)"; sleep 3.4; else echo "INNER DOOR LEFT OPEN"; fi
py "d.teleport('client', -90, -1900, 60)"; sleep 0.4
py "d._lookers.clear(); d.teleport('server', 110, -1745, 90)"; sleep 1; py "d.look_at('server', (86,-1647,282), True)"; sleep 0.8
py "s9.cwatch('$W', 9.0, 'PULL')"
case "${ACTION:-lever}" in
  event) L=$(mark); $B "server|EventBlowout"; waitlog $L "Draft started" 12 >/dev/null && echo "EVENT $L" || echo "NO DRAFT"; sleep 3 ;;
  pop)   L=$(mark); $B "server|DoorPop"; waitlog $L "Draft started" 12 >/dev/null && echo "POP $L" || echo "NO DRAFT" ;;
  *)     L=$(mark); py "f5.press('server','E',2.4,0.25)"; waitlog $L "Express Disembarkation lever by" 6 >/dev/null && echo "PULLED $L" || echo "NOT PULLED" ;;
esac
sleep 8; py "d._lookers.clear()"; py "s9.items('POST')"; sleep 0.5
$B "server|ManifestStatus" "server|CrateStatus"; sleep 1.5
if [ "${BAGS:-0}" = "1" ]; then sleep 2; $B "@py|import importlib, m14probe; importlib.reload(m14probe); m14probe.state('POST10', ['L-', 'C-'])"; sleep 2; fi
tail -n +$L $LOG | grep -a "Blowout\|blowout\|popped\|Door pop\|Draft: jettison\|Jettison path\|Draft started\|STATE POST10\|Lost luggage\|lost luggage\|\[Pull\]\|Lost overboard\|lost overboard\|Fee recorded\|CW PULL\|CWATCH\|\[S9\] ITEM POST\|clamp\|Clamp\|snapp\|Manifest (" | grep -av "Bridge\]\|CW PULL [0-9]" | cut -c12-24,30-330 | head -40
echo "DONE $(mark)"
