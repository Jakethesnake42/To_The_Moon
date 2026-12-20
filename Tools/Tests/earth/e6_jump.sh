#!/bin/bash
# Earth launch E6 recheck (54cad88 / d979e8e): a jump back to Boarding after a real launch (Lvl_CargoRun, 2P PIE running,
# lag set). Cargo run, the gyro switched off after signing (rough ride armed), the client pilots: AUTO off at 95 m and
# e3t's 'posts' program knocks the right edge posts, AUTO on again, hold short, clearance, roll, climb, Cruise. Then
# MissionJump Boarding: e6t.state (field, Origin, exposure, gear) and e3t.posts on both, the reset log lines, windshield
# shots. Then the second go: the gyro back on, the checklist again, the same posts run: fees bill again, roughness 1.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1; source earth/e6_lib.sh
e6pre
$B "@py|import importlib, e3t; importlib.reload(e3t)" >/dev/null; sleep 0.3
E6Q="$E6Q, e3t"
gyro() { q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6; q "d.teleport('server', -120, -2720, -90)" 0.8
         q "p.aim('server','PF_GyroToggle')" 1.0; q "p.use('server','PF_GyroToggle')" 1.5; }
go() {  # $1 = tag: seat the client, turn the key, the posts run, back on AUTO, up to Cruise
  q "d.stop('client'); d.teleport('client', 0, -2300, -90)" 0.6
  q "d.teleport('client', -58, -2620, -90)" 0.8
  q "p.use('client', 'FD_PilotSeat')" 2.5
  q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
  q "d.teleport('server', -95, -2700, -90)" 0.8
  q "p.aim('server','PF_LaunchKey')" 1.2
  K=$(mark); echo "KEY $1 $K"
  q "p.use('server','PF_LaunchKey',4.0)" 4.6
  waitlog $K "Off-block\|off-block" 15 >/dev/null
  q "d.teleport('server', 0, -2300, -90)" 0.6
  q "d.teleport('server', 60, -2050, -90); d.set_view('server', -10, -90)" 0.8
  q "e3t.posts('server'); e3t.posts('client')" 0.8
  q "e3t.run(300, 'posts')" 0.5
  waitlog $K "E3T\] STATE wantoff" 90 >/dev/null; $B "client|NavAuto off"; sleep 1
  waitlog $K "E3T\] STATE wanton" 150 >/dev/null; $B "client|NavAuto on"; sleep 1
  waitlog $K "Gibby Ground: cleared for takeoff" 120 >/dev/null; q "e3t.stop()" 0.5
  waitlog $K "Phase 4/9: Cruise" 150 >/dev/null; sleep 4
  echo "== $1 log"; tail -n +$K $LOG | grep -a "Gibby Ground\|Fee recorded\|roughness\|Rough ride\|rough ride\|GYRO\|E3T\] \(POSTS\|SUM\)\|Phase [0-9]" | grep -av "Bridge\]" | cut -c12-24,30-260 | head -30
}
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 2; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
gyro; $B "server|ChecklistStatus"; sleep 0.8
go first
J=$(mark); echo "JUMP $J"; $B "server|MissionJump Boarding"; sleep 3
q "e6t.state('after jump')" 0.5
q "e3t.posts('server'); e3t.posts('client')" 0.8
$B "server|NavStatus" >/dev/null; $B "server|ChecklistStatus" >/dev/null; $B "server|MissionStatus" >/dev/null; sleep 1.5
q "d.key('client','SpaceBar',0.2)" 1.5
q "d.teleport('server', 0, -2300, -90); d.teleport('client', 0, -2300, -90)" 0.8
q "d.teleport('server', 40, -2640, -90); d.teleport('client', -40, -2640, -90)" 0.8
q "d.look_at('server', (0, -6000, 100), keep=True); d.look_at('client', (0, -6000, 100), keep=True)" 1.5; cap4 e6J_after_jump_windshield
q "d.teleport('server', 0, -1000, 90); d.teleport('client', 0, -1000, 90)" 0.8
q "d.teleport('server', -900, -600, -90); d.teleport('client', -900, -600, -90)" 1.2
q "d.look_at('server', (-32250, -381300, 60000), keep=True); d.look_at('client', (-12000, -10000, 100), keep=True)" 1.5; cap4 e6J_after_jump_outside
echo "== jump log"; tail -n +$J $LOG | grep -a "Jumped back\|-> Parked\|Phase [0-9]\|Exterior:\|E6T\] STATE\|E3T\] POSTS\|Nav Parked\|Checklist\|GYRO\|Fees:\|  Fee:\|Error" | grep -av "Bridge\]" | cut -c12-24,30-300 | head -40
# the second go
q "d.teleport('server', 0, -1000, -90); d.teleport('client', 0, -1000, -90)" 0.8
q "d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
G=$(mark); $B "server|ChecklistStatus"; sleep 1
if tail -n +$G $LOG | grep -a "  GYRO:" | tail -1 | grep -q "now: no"; then echo "GYRO still off after the jump: switching it on"; gyro; else echo "GYRO on after the jump"; fi
q "d.teleport('server', 0, -2300, -90)" 0.6; q "d.teleport('server',60,-1380,-90)" 1
$B "server|CargoToHold All"; sleep 2; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
$B "server|ChecklistStatus"; sleep 0.8
S=$(mark); tail -n +$J $LOG | grep -a "GYRO" | tail -2 | cut -c30-200
go second
$B "server|MissionStatus"; sleep 1.5
echo "== second log"; tail -n +$S $LOG | grep -a "GYRO\|roughness\|Fee recorded\|  Fee:\|Fees:" | grep -av "Bridge\]" | cut -c12-24,30-260 | head -30
echo "DONE $(mark)"
