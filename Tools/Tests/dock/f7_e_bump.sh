#!/bin/bash
# F7 run E (2P PIE, Lvl_CargoRun): the pilot's manual approach and the bumps.
#  1. Manual approach: AUTO off at Docking, DockGate (150 m short of the gate at 12 m/s), the host holds throttle 0.1
#     (NavInput 0 0 0 0.1) and flies straight through the 16 m gate; the turnaround.
#  2. The client mans the station; backs in at 1 m/s all the way (lever never eased): a bump (Light, the engine bay), the
#     kick toward the rear door (a loose crate's velocity), the 8 m bounce; the lever back to HOLD.
#  3. Then 1.5 m off to port (operator's right, +X) at 0.4 m/s: the port pod takes it.
#  4. Then a clean dock.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dock; source f7_lib.sh
loadf7; M=$(mark); M0=$M; echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
FIELD=off lcruise
py "f7.man('client')"; sleep 3
py "d.teleport('server', -58, -2440, -90); d.look_at('server', (-58, -3200, 140), keep=True)"; sleep 1
toarrive $M 120; echo "ARRIVE $(mark)"
$B "server|NavAuto off"; sleep 0.3; $B "server|DockGate"; sleep 0.3; $B "server|NavInput 0 0 0 0.1"
py "f7.track(400, 1.0, ('server',), 'E')"
sleep 5; capl f7_e_gate_cockpit_1
waitlog $M "Gate crossed\|gate overspeed\|missed the gate\|no gate" 60; sleep 0.5
since $M "Gate crossed\|gate" | grep -a "\[Dock\]" | cut -c40-260
waitlog $M "Phase Turnaround -> BackIn" 40
$B "server|NavInput off"
# 2: hard all the way
K0=$(mark); py "f7.fly('client', far=1.0, near=1.0, near_m=0.0)"
py "f7.kick(90)"; waitlog $K0 "CONTACT" 90; sleep 0.3; capl f7_e_bump_1
py "f7.unfly('client')"; waitlog $K0 "Phase Bounce -> BackIn\|Bounce -> BackIn\|bounce done" 30; sleep 1; ds client; ds server
# 3: 1.5 m to port, slow
K0=$(mark); py "f7.fly('client', far=1.0, near=0.4, near_m=6.0, aim=(1.5, 0.0))"
waitlog $K0 "CONTACT" 120; sleep 0.3; capl f7_e_bump_2
py "f7.unfly('client')"; waitlog $K0 "Bounce -> BackIn\|bounce done" 30; sleep 1
# 4: clean
K0=$(mark); py "f7.fly('client')"
waitlog $K0 "LATCHED" 120; echo "LATCHED $(mark)"
waitlog $K0 "Phase 7/9: Cargo Unload" 15
$B "server|ShipDamageStatus server"; sleep 1
dlog $M0 | grep -av "F7T. E " | tail -100
since $M0 "ShipDamage\|Zone\|zone\|bill\|Bill" | grep -av "Bridge\]\|F7T" | cut -c30-260 | tail -20
