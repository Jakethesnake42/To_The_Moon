#!/bin/bash
# Stage 11 final retest, tests 3-6. Run in a mission whose rear door is already blown (after s11_final_sill.sh).
#  4a: the client ejected, ThrowAt crew 200 (caught), the reel left off: the ring stays out on its rope with the client
#      on it; then a new mission (bcruise = MissionStart): expect "back on its hook (mission start)", full rope, reeling
#      off, and "home for the new mission ...: a reset, not a rescue" with no bonus line.
#  5:  door shut (new mission): PaxEject P-01, ThrowAt pax 250, Reel on 10 s: one shut-door warning line; then the door
#      blown (host on a handle, client in the cockpit) with the reel still on: P-01 comes in (test 3: bonus 125).
#  4b: the client ejected and ring-rescued in this mission: bonus 50.
#  6:  PaxEject P-02: the passenger's MoodIcon / WantIcon / MoodText hidden on both machines while outside, shown again
#      once inside (ring rescue). ICON lines.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
icons() { py "[s11.log('ICON $1 %s %s' % (w, [(c.get_name(), c.is_visible()) for c in s11.px.pax(s11.d.pc(w))['P-02'].get_components_by_class(unreal.SceneComponent) if any(k in c.get_name() for k in ('Mood','Want'))])) for w in ('server','client')]"; }
reel() { $B "server|ttm.Ring.Reel on"; local m=$(mark); for i in $(seq 1 ${2:-10}); do sleep 2; $B "server|ttm.Ring.Status"; tail -n +$m $LOG | grep -aq "$1" && break; done; $B "server|ttm.Ring.Reel off"; sleep 1; }
M=$(mark); echo "4a MARK $M"
$B "client|CrewEject me"; sleep 2; $B "server|RingTimer 120"; $B "server|ttm.Ring.ThrowAt crew 200"; sleep 4; $B "server|ttm.Ring.Status"; sleep 1
bcruise >/dev/null 2>&1; sleep 1; $B "server|ttm.Ring.Status"; sleep 1
tail -n +$M $LOG | grep -a "\[Ring\]\|home for the new mission\|rescued\|bonus\|MissionStart Passenger" | grep -av "Bridge\]" | cut -c40-260
M=$(mark); echo "5 MARK $M"
$B "server|PaxEject P-01"; sleep 2; $B "server|RingTimer 120"; $B "server|ttm.Ring.ThrowAt pax 250"; sleep 4
tail -n +$M $LOG | grep -aq "catches the life ring" || { $B "server|ttm.Ring.ThrowAt pax 250"; sleep 4; }
$B "server|ttm.Ring.Reel on"; sleep 10
echo "warnings so far: $(tail -n +$M $LOG | grep -a "Warning: \[Ring\]\|shut" | grep -av Bridge | wc -l)"
py "d.teleport('client',-58,-2470,-90); s11.at('server','BO_Handle_Rib1400_P',55)"; sleep 1.2; py "s11.hold('server','BO_Handle_Rib1400_P',8)"; sleep 0.8
$B "server|EventBlowout"; for i in $(seq 1 12); do sleep 2; tail -n +$M $LOG | grep -aq "Ploom rescued" && break; done; $B "server|ttm.Ring.Reel off"; sleep 1
tail -n +$M $LOG | grep -a "\[Ring\]\|Ploom rescued\|Ploom is back\|shut" | grep -av "Bridge\]\|Status:" | cut -c30-260
M=$(mark); echo "4b MARK $M"
py "d.teleport('client',-40,-700,90)"; sleep 1.2; $B "client|CrewEject me"; sleep 2; $B "server|RingTimer 120"
py "d._lookers.clear(); d.teleport('server',-60,-560,90); d.look_at('server',(0,200,150),keep=True)"
$B "server|ttm.Ring.ThrowAt crew 200"; sleep 4; tail -n +$M $LOG | grep -aq "catches the life ring" || { $B "server|ttm.Ring.ThrowAt crew 200"; sleep 4; }
$B "server|ttm.Ring.Reel on"; MR=$(mark); shot=0; for i in $(seq 1 12); do sleep 0.7; [ $shot = 0 ] && tail -n +$MR $LOG | grep -aq "through the door" && { cap11 s11_FS_crew_through; shot=1; }; tail -n +$MR $LOG | grep -aq "rescued (cause" && break; sleep 1; done; sleep 2; $B "server|ttm.Ring.Reel off"; sleep 1
tail -n +$M $LOG | grep -a "\[Ring\]\|rescued" | grep -av "Bridge\]\|Status:" | cut -c40-230
M=$(mark); echo "6 MARK $M"
icons inside_before; $B "server|PaxEject P-02"; sleep 3; $B "server|RingTimer 120"; icons outside
py "d._lookers.clear(); c=s11.px.pos('server','P-02'); d.teleport('server',-40,-450,90); d.look_at('server',(c.x,c.y,c.z+40)); d.teleport('client',60,-480,90); d.look_at('client',(c.x,c.y,c.z+40))"; sleep 1; cap11 s11_FS_icons_outside
$B "server|ttm.Ring.ThrowAt pax 250"; sleep 4; reel "Vandersnoot rescued" 10; sleep 2; icons inside_after
tail -n +$M $LOG | grep -a "\[S11\] ICON\|Vandersnoot rescued" | grep -av Bridge | cut -c40-400
