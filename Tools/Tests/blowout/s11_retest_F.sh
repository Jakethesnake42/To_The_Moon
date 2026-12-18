#!/bin/bash
# Stage 11 retest F: the visible Recovery Tug #7. A fresh passenger run, the rear door blown (host on a handle, client in
# the cockpit), mission HUD lines off. F1: PaxEject P-01, RingTimer 1: the 10 s wait watched from the doorway (host) and
# the hold (client); TUG lines every second (the ARecoveryTugVisual actors in both worlds and the floater's hidden flag);
# shots at +4, +8, +10.5 s (the server-world list is (location, hidden)). F2: the same with CrewEject (client, its own view). F3: the turn-back (CrewEject, RingTimer 1,
# the client puffs back in during the wait). F4: late join during the wait (PaxEject P-02, RingTimer 1, client|reconnect
# at +3 s). After each, the tug count 8 s later. PART picks one (1..4) or all.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
TUGS="[s11.log('TUG %s %s' % (w, [(s11._f(t.get_actor_location()), t.get_editor_property('hidden')) for t in unreal.GameplayStatics.get_all_actors_of_class(d.pc(w), unreal.RecoveryTugVisual)])) for w in ('server','client')]"
tugwatch() { local n=$1; for i in $(seq 1 $n); do py "$TUGS"; sleep 1; done; }
part() { [ -z "$PART" ] || [ "$PART" = "$1" ]; }
if [ "${SKIPGO:-0}" != "1" ]; then
  bcruise
  py "d.teleport('client',-58,-2470,-90); s11.at('server','BO_Handle_Rib1400_P',55)"; sleep 1.2; py "s11.hold('server','BO_Handle_Rib1400_P',8)"; sleep 0.8
  $B "server|EventBlowout"; sleep 7.5; $B "server|MissionHUD" "client|MissionHUD"
fi
if part 1; then
  M=$(mark); echo "F1 MARK $M"
  $B "server|PaxEject P-01"; sleep 3
  py "d._lookers.clear(); c=px.pos('server','P-01'); d.teleport('server',0,-450,90); d.look_at('server',(c.x,c.y+200,c.z),keep=True); d.teleport('client',-80,-700,90); d.look_at('client',(c.x,c.y+200,c.z),keep=True)"; sleep 1
  $B "server|RingTimer 1"; sleep 2
  py "$TUGS"; sleep 1; py "$TUGS"; cap11 s11_RF_tug_in; sleep 2; py "$TUGS"; sleep 1; py "$TUGS"; cap11 s11_RF_tug_near; sleep 1.2; py "$TUGS"; cap11 s11_RF_tug_net; py "$TUGS"; sleep 1; py "$TUGS"; cap11 s11_RF_tug_leave
  tugwatch 9
  tail -n +$M $LOG | grep -a "\[S11\] TUG\|Tug \|tug pickup\|Tug pickup" | grep -av Bridge | cut -c40-260
fi
if part 2; then
  M=$(mark); echo "F2 MARK $M"
  $B "client|CrewEject me"; sleep 3; py "d._lookers.clear(); d.look_at('client',(0,600,150))"; $B "server|RingTimer 1"; sleep 4
  py "$TUGS"; cap11 s11_RF_crew_tug_in; sleep 3; py "$TUGS"; cap11 s11_RF_crew_tug_net; sleep 1.5; py "$TUGS"
  tugwatch 9
  tail -n +$M $LOG | grep -a "\[S11\] TUG\|Tug \|ug pickup" | grep -av Bridge | cut -c40-260
fi
if part 3; then
  M=$(mark); echo "F3 MARK $M"
  py "d._lookers.clear(); d.teleport('client',-40,-800,90)"; sleep 1
  $B "client|CrewEject me"; sleep 1.5; $B "server|RingTimer 1"; sleep 2.5
  py "s11.mon(14,0.5,'F3'); d.look_at('client',(0,-560,150))"; sleep 0.3; py "d.key('client','SpaceBar',0.12)"; sleep 0.8; py "d.key('client','SpaceBar',0.12)"; sleep 0.8; py "d.key('client','SpaceBar',0.12)"
  py "$TUGS"; sleep 1.5; py "$TUGS"; cap11 s11_RF_turnback; sleep 1; py "$TUGS"
  tugwatch 9
  tail -n +$M $LOG | grep -a "\[S11\] TUG\|Tug \|ug pickup\|tug cancelled\|rescued" | grep -av Bridge | cut -c40-260
fi
if part 4; then
  M=$(mark); echo "F4 MARK $M"
  $B "server|PaxEject P-02"; sleep 2; $B "server|RingTimer 1"; sleep 1
  $B "client|reconnect"; waitlog $M "Join succeeded" 30 >/dev/null; sleep 0.5
  py "$TUGS"; py "d._lookers.clear(); c=px.pos('server','P-02'); d.teleport('client',0,-450,90); d.look_at('client',(c.x,c.y+200,c.z))"; sleep 0.8; cap11 s11_RF_latejoin; py "$TUGS"
  tugwatch 10
  tail -n +$M $LOG | grep -a "\[S11\] TUG\|Tug \|ug pickup\|Join succeeded" | grep -av Bridge | cut -c40-260
fi
