#!/bin/bash
# E4 fix recheck D1 (Lvl_PassengerRun, 2P PIE running, lag set): a Mixed run on AUTO with the 4 passengers STANDING in
# the cabin. GYRO=on (default): no "[Pax] ... stumbles" on the roll or in the climb. GYRO=off: they stumble.
# Also (GYRO=on run): stat unit on the server through the climb and at the swap, and the field fog A/B in the climb at
# about 300 m (shot, the ExponentialHeightFog hidden for one shot, shown again).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE5; mkdir -p $S; M14SHOTS=$S; source mixed/m14_lib.sh >/dev/null 2>&1
GYRO=${GYRO:-on}
$B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('earth','preflight','mixed','shore','passengers') if 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x not in sys.path]" >/dev/null
$B "@py|import cargo_driver as d; [unreal.SystemLibrary.execute_console_command(d.pc(n),'Input.-key %s' % k,d.pc(n)) for (_,n,k) in list(d._keys)]; d._keys.clear(); h=d._handle[0]; (unreal.unregister_slate_post_tick_callback(h) if h is not None else None); d._handle[0]=None; d.install()" >/dev/null; sleep 0.5
Q="import importlib, e4look, pf_driver as p, cargo_driver as d"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M GYRO $GYRO"
$B "server|EventBlowoutRoll off" "server|NavField template"; sleep 0.5
$B "server|MissionStart Mixed"; sleep 2
q "d._lookers.clear(); d.teleport('server',60,-2100,-90); d.teleport('client',-60,-2000,-90)" 1
$B "server|PaxAboard All"; sleep 2
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
if [ "$GYRO" = "off" ]; then
  q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
  # PassengerRun: the seat belt sign switch sits 14 cm +X of the gyro toggle, so come at it from -X (from x -40 the
  # trace hits the sign switch)
  G=$(mark)
  q "d.teleport('server', -120, -2720, -90)" 0.8
  q "p.aim('server','PF_GyroToggle')" 1.0
  q "p.use('server','PF_GyroToggle')" 1.5
  if ! tail -n +$G $LOG | grep -aq "Gyro switched off"; then echo "GYRO TOGGLE MISSED"; tail -n +$G $LOG | grep -a "Use begin" | cut -c30-160; fi
fi
$B "server|PaxStand All"; sleep 1.5
$B "server|ChecklistStatus" "server|PaxStatus"; sleep 1
q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -95, -2700, -90)" 0.8
q "p.aim('server','PF_LaunchKey')" 1.2
K=$(mark)
q "p.use('server','PF_LaunchKey',4.0)" 0.3
waitlog $K "Off-block\|off-block" 15 >/dev/null; sleep 1
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', 60, -2250, 90); d.set_view('server', -10, 90)" 0.8
$B "server|PaxStand All"; sleep 1
R=$(waitlog $K "Takeoff: throttle up" 150 >/dev/null; mark); echo "ROLL $R"
$B "server|PaxStatus"; sleep 1
if [ "$GYRO" = "on" ]; then $B "server|stat unit"; fi
sleep 5; cap14 e5_D1_roll_gyro$GYRO
waitlog $R "LIFT-OFF" 40 >/dev/null
if [ "$GYRO" = "on" ]; then
  sleep 3.2; cap14 e5_D1_climb_fog
  q "e4look.hide('ExponentialHeightFog', True)" 0.6; cap14 e5_D1_climb_nofog
  q "e4look.hide('ExponentialHeightFog', False)" 0.2
  W=$(waitlog $R "The swap under the white-out" 40 >/dev/null; mark); cap14 e5_D1_swap_statunit
  $B "server|stat none"
fi
waitlog $R "Takeoff done" 40 >/dev/null; sleep 0.3
$B "server|PaxStatus"; sleep 1
T=$(grep -an "Takeoff done" $LOG | tail -1 | cut -d: -f1)
echo "== log"; tail -n +$K $LOG | grep -a "Roll consequences\|consequence\|Rough\|\[Pax\] .* \(thrown\|stumbles\)\|Takeoff: \(throttle\|LIFT\)\|Takeoff done\|PaxStatus:   P\|Cabin:\|GYRO\|HIDE" | grep -av "Bridge\]" | cut -c12-24,30-230 | head -60
echo "== stumbles roll->top: $(tail -n +$R $LOG | head -n $(( ${T:-999999999} - R + 1 )) | grep -ac '\[Pax\] .* stumbles')"
echo "DONE $(mark)"
