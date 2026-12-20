#!/bin/bash
# Earth launch E6 recheck (d979e8e): a passenger run to Cruise, then MissionJump Boarding (Lvl_PassengerRun, 2P PIE
# running, lag set). Before and after the jump: the PassengerCharacter actors in each world (names, count) and PaxStatus.
# Expect "Jumped back before the Launch after the gate: the passenger manifest resets as at MissionStart.", the old
# passengers gone, a fresh roster on both machines, boarding open.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1; source earth/e6_lib.sh
e6pre
roster() { q "[e6t.log('PAX %s %s: %d %s' % ('$1', w, len(l), sorted(l))) for w in ('server','client') for l in [[a.get_name() for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(w), unreal.PassengerCharacter) if not a.get_editor_property('hidden')]]]" 0.8; }
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Passenger"; sleep 3
q "d._lookers.clear(); d.teleport('server',60,-2100,-90); d.teleport('client',-60,-2000,-90)" 1
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
L=$(mark); $B "server|LaunchNow"; waitlog $L "Phase 4/9: Cruise\|Phase [0-9]*/[0-9]*: Cruise" 40 >/dev/null; sleep 4
roster cruise; $B "server|PaxStatus" >/dev/null; sleep 1
J=$(mark); echo "JUMP $J"; $B "server|MissionJump Boarding"; sleep 4
roster afterjump; q "e6t.state('pax after jump')" 0.5
$B "server|PaxStatus" >/dev/null; $B "server|MissionStatus" >/dev/null; sleep 1.5
q "d.teleport('server', 0, -1000, 90); d.teleport('client', 0, -1000, 90)" 0.8
q "d.teleport('server', 100, 300, 90); d.teleport('client', -100, 300, 90)" 1.2
q "d.look_at('server', (300, 3000, 0), keep=True); d.look_at('client', (-300, 3000, 0), keep=True)" 2; cap4 e6J_pax_after_jump_gate
sleep 8; roster afterjump_10s
echo "== log"; tail -n +$L $LOG | grep -a "Jumped back\|-> Parked\|Phase [0-9]\|E6T\] \(PAX\|STATE\)\|Boarding\|boarding\|manifest\|Manifest\|PaxStatus\|Pax.*aboard\|roster\|Roster\|Exterior:\|Error\|error" | grep -av "Bridge\]" | cut -c12-24,30-330 | head -60
echo "DONE $(mark)"
