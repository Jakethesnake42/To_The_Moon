#!/bin/bash
# Stage 14c: where Vandersnoot ends up walking to C-03 when it sits at X,Y (env CX, CY; default the port aft corner by
# the inner bulkhead, where a hard left bank leaves it). Mixed run, Cruise, sign off, PaxFret P-02; his position every
# 3 s for 36 s. 2P PIE in Lvl_PassengerRun, already started.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14c; source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage12/s12_lib.sh >/dev/null 2>&1; loads12 >/dev/null 2>&1
PQ="import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe)"
q() { $B "@py|$PQ; $1" >/dev/null; sleep ${2:-0.6}; }
CX=${CX:--165}; CY=${CY:--1564}; TAG=${TAG:-corner}
M=$(mark); echo "MARK $M"
if [ "${SKIPGO:-0}" != "1" ]; then
$B "server|EventBlowoutRoll off" "server|NavField off"; $B "server|MissionStart Mixed"; sleep 2
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1
q "d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -2000, -90)" 1
q "m14probe.place('C-03', 0, -1480, 40)" 3
$B "server|ReadyToLaunch"; sleep 2; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M "Cruise (untimed" 200 >/dev/null; $B "server|NavFuel 100"; sleep 1
fi
q "m14probe.place('C-03', $CX, $CY, 40)" 3; $B "server|SeatBeltSign off"; sleep 1.5
F=$(mark); $B "server|PaxFret P-02"; sleep 0.5
for i in $(seq 1 12); do $B "@py|import px, cargo_driver as d; a=px.pax(d.pc('server'))['P-02']; c=[x for x in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.CargoCrate) if 'Fragile' in x.get_name()][0]; l=a.get_actor_location(); k=c.get_actor_location(); unreal.log('[P02] $TAG t%d at (%.0f, %.0f) crate (%.0f, %.0f) d2 %.0f' % ($i*3, l.x, l.y, k.x, k.y, ((l.x-k.x)**2+(l.y-k.y)**2)**0.5))" >/dev/null; sleep 3; done
tail -n +$F $LOG | grep -a "\[P02\]\|Vandersnoot" | grep -av "Bridge\]\|mood" | cut -c12-24,30-220
q "d._lookers.clear(); d.teleport('client', 0, -1900, 90); d.look_at('client', ($CX, $CY, 60), True)" 1.5; cap14 m14c_spot_$TAG
