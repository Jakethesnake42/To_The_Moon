#!/bin/bash
# Stage 14c fix retest (98dfa89, the reachable stand spot). 2P PIE in Lvl_PassengerRun, Mixed run, C-03 strapped at launch,
# Cruise on AUTO. In Cruise C-03 moves (over 300 cm: a re-anchor) to the port aft corner by the inner bulkhead (-165,-1564).
#   CASE=a  corner only: sign off, PaxFret P-02; his position every 3 s for 45 s (hold side of the bulkhead is y > -1639)
#   CASE=b  boxed in: C-04 east of it, C-01 aft of it, L-04 trunk at the gap: expect "I can't get near it!" and back to 1B
#   CX, CY: where C-03 goes in Cruise (default the corner). NAVSPOT=1 logs the stand spots tried (m14c_navspot.py). C04X, C04Y: where C-04 rides (default (80,-700)).
#   CASE=d  no crate walk: a Calm want held open in Cruise; a roll hit logs one "can't open yet" line, not one every 2 s
#   CASE=c  the client seals the inner door before he leaves: he knocks
# Shots ${PREFIX:-fix_m14c}_<case>_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14c; source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage12/s12_lib.sh >/dev/null 2>&1; loads12 >/dev/null 2>&1
PQ="import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe)"
q() { $B "@py|$PQ; $1" >/dev/null; sleep ${2:-0.6}; }
pz() { $B "@py|import cargo_driver as d, pf_driver as p, px, s12; $1" >/dev/null; sleep ${2:-0.8}; }
CASE=${CASE:-a}; R=${PREFIX:-fix_m14c}_$CASE
M=$(mark); echo "MARK $M CASE $CASE"
$B "server|EventBlowoutRoll off" "server|NavField off"; $B "server|MissionStart Mixed"; sleep 2
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1
q "d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -2000, -90)" 1
q "m14probe.place('C-03', 0, -1480, 40)"; q "m14probe.place('C-01', -80, -700, 40)"; q "m14probe.place('C-04', ${C04X:-80}, ${C04Y:--700}, 40)"; q "m14probe.place('L-04', 102, -880, 120)" 3
$B "server|ReadyToLaunch"; sleep 2; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M "Cruise (untimed" 200 >/dev/null; $B "server|NavFuel 100"; sleep 0.5; C0=$(mark); echo "CRUISE $C0"
if [ "$CASE" = "d" ]; then
  # A Calm want held open (re-asked every 20 s) while the once-per-flight roll comes due: a hit logs one pending line
  $B "server|SeatBeltSign off"; sleep 0.5; for i in 1 2 3 4; do $B "server|PaxWant P-02 Calm"; sleep 20; done
  tail -n +$C0 $LOG | grep -a "Vandersnoot" | grep -a "roll\|can't open yet\|wants to know\|PaxWant" | cut -c12-24,30-220
  echo "PENDING LINES $(tail -n +$C0 $LOG | grep -ac "can't open yet")"; echo "DONE $(mark)"; exit 0
fi
q "m14probe.place('C-03', ${CX:--165}, ${CY:--1564}, 40)" 2
if [ "$CASE" = "b" ]; then
  q "m14probe.place('C-04', -60, -1560, 40)" 1.5; q "m14probe.place('C-01', -165, -1460, 40)" 1.5; q "m14probe.place('L-04', -75, -1450, 40)" 2.5
  q "m14probe.state('boxed', ['C-0', 'L-04'])" 1; tail -n +$C0 $LOG | grep -a "STATE boxed" | sed -E 's/rem=None rel=(True|False) //g' | cut -c48-200
fi
[ -n "$NAVSPOT" ] && { $B "@py|import importlib, m14c_navspot; importlib.reload(m14c_navspot); m14c_navspot.run('C-03', 10)" >/dev/null; sleep 1.5; tail -n +$C0 $LOG | grep -a "NAVSPOT\]" | cut -c48-230; }
$B "server|SeatBeltSign off"; sleep 1.5; F=$(mark); $B "server|PaxFret P-02"; sleep 0.5
if [ "$CASE" = "c" ]; then q "d.teleport('client', 0, -1730, 90)" 0.6; pz "p.use('client','EVA_Wheel_Hold', 2.4)" 3.4; q "d.teleport('client', -90, -1900, 60)" 0.4; fi
N=${SAMPLES:-16}
for i in $(seq 1 $N); do $B "@py|import px, cargo_driver as d; a=px.pax(d.pc('server'))['P-02']; c=[x for x in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.CargoCrate) if 'Fragile' in x.get_name()][0]; l=a.get_actor_location(); k=c.get_actor_location(); unreal.log('[P02] $CASE t%d at (%.0f, %.0f) %s, crate (%.0f, %.0f) d2 %.0f' % ($i*3, l.x, l.y, 'hold side' if l.y > -1639 else 'cabin side', k.x, k.y, ((l.x-k.x)**2+(l.y-k.y)**2)**0.5))" >/dev/null; sleep 3; done
tail -n +$F $LOG | grep -a "\[P02\]\|Vandersnoot\|Inner door" | grep -av "Bridge\]\|smooth flight" | cut -c12-24,30-220
q "d._lookers.clear(); d.teleport('client', 0, -1900, 90); d.look_at('client', (-165, -1564, 60), True)" 1.5
pz "px.face('server', 'P-02', 150)" 1.2; cap14 ${R}_end
$B "server|PaxStatus"; sleep 1; tail -n +$F $LOG | grep -a "PaxStatus:   P-02" | sed 's/.*PaxStatus: *//' | cut -c1-200 | tail -1
echo "STUCK LINES $(tail -n +$F $LOG | grep -ac 'Vandersnoot is stuck')"
echo "DONE $(mark)"
