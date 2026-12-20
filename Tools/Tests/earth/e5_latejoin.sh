#!/bin/bash
# Earth launch E5 late join (Lvl_CargoRun, 2P PIE running, lag set). The client leaves and joins again with `reconnect`
# (a fresh join on the same PIE client): WHEN=cruise (LaunchNow, then 4 s into Cruise) or WHEN=climb (the host's
# launch key, AUTO taxi and climb with nobody in the seat, the client reconnects 3 s after lift-off). After the join:
# the client's sky state (e5t), its [Sky] lines, the space sky, no white flash, and shots.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1
S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE5; mkdir -p $S; M14SHOTS=$S; source mixed/m14_lib.sh >/dev/null 2>&1
WHEN=${WHEN:-cruise}
$B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('earth','preflight','mixed','shore','passengers') if 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x not in sys.path]" >/dev/null
$B "@py|import cargo_driver as d; [unreal.SystemLibrary.execute_console_command(d.pc(n),'Input.-key %s' % k,d.pc(n)) for (_,n,k) in list(d._keys)]; d._keys.clear(); h=d._handle[0]; (unreal.unregister_slate_post_tick_callback(h) if h is not None else None); d._handle[0]=None; d.install()" >/dev/null; sleep 0.5
Q="import importlib, e4t, e5t, e5look, e4look, pf_driver as p, cargo_driver as d"
$B "@py|import importlib, e4t, e5t, e5look, e4look; importlib.reload(e5t)" >/dev/null; sleep 0.5
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 1.5
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
if [ "$WHEN" = "cruise" ]; then
  L=$(mark); $B "server|LaunchNow"
  waitlog $L "Phase.*Cruise" 40 >/dev/null; sleep 4
else
  q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
  q "d.teleport('server', -95, -2700, -90)" 0.8
  q "p.aim('server','PF_LaunchKey')" 1.2
  L=$(mark)
  q "p.use('server','PF_LaunchKey',4.0)" 0.3
  waitlog $L "Off-block\|off-block" 15 >/dev/null; sleep 1
  q "d.teleport('server', 0, -2300, -90)" 0.6
  q "d.teleport('server', 55, -2660, -90); d.set_view('server', 2, -92)" 0.8
  waitlog $L "LIFT-OFF" 200 >/dev/null; sleep 3
fi
J=$(mark); echo "JOIN $J"
q "e5t.stop()" 0.2
$B "client|reconnect"
waitlog $J "\[Client\] Exterior\|Join succeeded" 30 >/dev/null; sleep 3
q "e5t.run(60, 0.1)" 1
if [ "$WHEN" = "climb" ]; then waitlog $J "The swap under the white-out" 40 >/dev/null; sleep 4; fi
q "d.teleport('client', 0, -2300, -90)" 0.6
q "d.teleport('client', -40, -2700, -90); d.set_view('client', 0, -90)" 2
cap14 e5_C_latejoin_$WHEN
q "e5t.stop(); e4look.env()" 1
echo "== log"; tail -n +$J $LOG | grep -a "\[Sky\]\|Exterior\]\|Exterior:\|E5T\] \(RUN\|EVENT\|POP\|CLEAR\|SUM\|ERR\)\|Join succeeded\|Welcome\|reconnect\|Phase [0-9]\|E4L\] ENV client \(SkyAtm\|Expon\|PostProcessVolume PPV_Field\|space\)\|Takeoff done\|booster\|Error\|error" | grep -av "Bridge\]" | cut -c12-24,30-300 | head -50
echo "== rows"; tail -n +$J $LOG | grep -a "E5T\] ROW" | cut -c40-300 | head -12
echo "DONE $(mark)"
