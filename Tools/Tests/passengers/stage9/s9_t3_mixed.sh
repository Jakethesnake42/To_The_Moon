#!/bin/bash
# Stage 9 test 3 (Docs/PassengerExtras_Plan.md section 6, "everything loose in the hold goes out"): a mixed run launched
# by hand: the first crate to the hold and strapped (PreflightAllDone), the second moved to the hold after the strapping
# (loose), then CheckSign, LaunchNow. In Cruise the client takes bag L-01 off the rack (real Grab) and drops it on the hold
# floor; the host seals the inner door and pulls the lever for real. Expect the loose crate and the bag lost overboard and
# billed, the strapped crate still in the hold. ITEM lines before and after; ManifestStatus, CrateStatus, PayoutStatus.
# A level has crates (Lvl_CargoRun) or passengers and bags (Lvl_PassengerRun), not both: STRAP=<id> LOOSE=<id> override the
# two ids (LOOSE=L-02 puts a bag loose in the hold on the passenger level), BAG=<id> picks the bag the client carries
# (BAG=none skips the carry). The Cruise leg is 45 s on Lvl_CargoRun: the pull has to come before Arrival (docked refusal).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9/s9_lib.sh
M=$(mark); echo "MARK $M"
$B "server|EventBlowoutRoll off" "server|NavField off"; sleep 0.3
$B "server|MissionStart Mixed"; sleep 1.5
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
py "d.teleport('server',60,-2100,-90); d.teleport('client',-60,-1000,90)"; sleep 1
I=$(mark); $B "server|ManifestStatus"; sleep 1
IDS=$(tail -n +$I $LOG | grep -ao "C-0[0-9]" | sort -u | head -2 | tr '\n' ' '); C1=$(echo $IDS | cut -d' ' -f1); C2=$(echo $IDS | cut -d' ' -f2)
C1=${STRAP:-$C1}; C2=${LOOSE:-$C2}
echo "CRATES strapped $C1, loose $C2"
# C1 strapped by PreflightAllDone while Boarding is open; C2 in after it (loose), then ReadyToLaunch closes Boarding (a crate
# still on the dock then is forfeited and can't be moved in later)
$B "server|CargoToHold $C1"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5
$B "server|CargoToHold $C2"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 2
$B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M "Phase 5/1[01]: Cruise" 150 >/dev/null; echo "CRUISE"; $B "server|PaxBelt All" "server|NavFuel 100"; sleep 1
py "s9.items('PRE')"; sleep 0.5
if [ "${BAG:-L-01}" != "none" ]; then
# the bag off the rack, dropped on the hold floor near the rear (real Grab, walk, Grab again to let go)
py "d._lookers.clear(); s9.goto_item('client', '${BAG:-L-01}')"; sleep 1.2
py "d.key('client','LeftMouseButton',0.15)"; sleep 1.0
py "d._lookers.clear(); d.walk('client', 0, -800, look='forward', speed=0.8)"; sleep 4
py "d.key('client','LeftMouseButton',0.15)"; sleep 1.5
fi
py "s9.items('DROP')"; sleep 0.5
$B "server|CrateStatus"; sleep 0.8
# everyone out of the hold, seal, pull
# the client seals the inner door, the host pulls
py "d.teleport('client', 0, -1730, 90)"; sleep 0.6; py "p.use('client','EVA_Wheel_Hold', 2.4)"; sleep 3.4
py "d.teleport('client', -90, -1900, 60)"; sleep 0.4
py "d._lookers.clear(); d.teleport('server', 110, -1745, 90)"; sleep 1; py "d.look_at('server', (86,-1647,282), True)"; sleep 0.8
py "s9.cwatch('$C2', 9.0, 'PULL')"   # the loose one on both machines (client follows, no snap)
L=$(mark); py "f5.press('server','E',2.4,0.25)"; waitlog $L "Express Disembarkation lever by" 6 >/dev/null; echo "PULLED"
sleep 8; py "s9.items('POST')"; sleep 0.5
$B "server|ManifestStatus" "server|CrateStatus" "server|PayoutStatus"; sleep 1.5
tail -n +$M $LOG | grep -a "CRATES\|\[S9\] ITEM\|\[S9\] GOTO\|Lost\|lost overboard\|Draft\|Burst\|CWATCH\|CW PULL\|Lost luggage\|strap\|Strap\|Fee recorded\|\[Lever\]\|Express Disembarkation lever by\|out of the rear door\|ejected\|Cruise leg\|refused" | grep -av "Bridge\]" | cut -c12-24,40-300 | head -120
