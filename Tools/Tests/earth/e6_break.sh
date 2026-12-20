#!/bin/bash
# Earth launch E6 break-it cases (Lvl_CargoRun, 2P PIE running, lag set). Every case: a fresh Earth cargo mission, the
# client in the pilot seat (AUTO), the host turns the launch key and stands on the flight deck; e6t watches both machines
# from the roll (pops, gear, hitches), `stat dumphitches` (50 ms) from the Punch to 6 s after the swap. CASE:
#   next  : MissionNext the instant the climb ends (at the swap log line): the booster must not light after Launch ended
#   dc    : the pilot client disconnects at the swap, AUTO carries on; the client reconnects in Cruise
#   pause : the listen host pauses 0.8 s into the white-out for 4 s, then unpauses
#   join  : (B) nobody seated; the client reconnects 3 s after lift-off (above the gear's 70 m): its gear must be hidden
# Then (all cases) MissionStart Cargo straight away: white 0, the field dome shown (blue), the gear back at the gate.
# CASE=boarding instead: LaunchNow, 5 s into Cruise, MissionJump Boarding (field back, Origin hidden, exposure snapped).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source shore/s13_lib.sh >/dev/null 2>&1; source earth/e6_lib.sh
e6pre
CASE=${CASE:-next}
M=$(mark); echo "MARK $M CASE $CASE"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 2
q "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)" 1
$B "server|CargoToHold All"; sleep 2; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1
if [ "$CASE" = "boarding" ]; then
  q "d.stop('client'); d.teleport('client', 0, -2300, -90)" 0.6
  q "d.teleport('client', -40, -2700, -90); d.set_view('client', 0, -90)" 0.8
  q "e6t.run(120, 0.1)" 0.3
  L=$(mark); $B "server|LaunchNow"
  waitlog $L "Phase 4/9: Cruise" 40 >/dev/null; sleep 5; cap4 e6C_boarding_cruise
  q "e6t.state('cruise')" 0.5
  J=$(mark); echo "JUMP $J"; $B "server|MissionJump Boarding"; sleep 0.3; cap4 e6C_boarding_0s3; sleep 3; cap4 e6C_boarding_3s
  q "e6t.stop()" 0.5
  q "e6t.state('after jump')" 0.5
  echo "== log"; tail -n +$L $LOG | grep -a "\[Sky\]\|Phase [0-9]\|E6T\] \(RUN\|EVENT\|POP\|CLEAR\|SUM\|HITCH\|STATE\|ERR\)\|exposure\|Exposure\|Error" | grep -av "Bridge\]" | cut -c12-24,30-330 | head -40
  echo "DONE $(mark)"; exit 0
fi
if [ "$CASE" != "join" ]; then
  q "d.stop('client'); d.teleport('client', 0, -2300, -90)" 0.6
  q "d.teleport('client', -58, -2620, -90)" 0.8
  q "p.use('client', 'FD_PilotSeat')" 2.5
  q "d.set_view('client', -5, -90)" 0.3
fi
q "d.stop('server'); d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', -95, -2700, -90)" 0.8
q "p.aim('server','PF_LaunchKey')" 1.2
K=$(mark)
q "p.use('server','PF_LaunchKey',4.0)" 4.6
waitlog $K "Off-block\|off-block" 15 >/dev/null
q "d.teleport('server', 0, -2300, -90)" 0.6
q "d.teleport('server', 55, -2660, -90); d.set_view('server', 2, -92)" 0.8
R=$(waitlog $K "Takeoff: throttle up" 150 >/dev/null; mark); echo "ROLL $R"
q "e6t.run(300, 0.25)" 0.3
waitlog $R "LIFT-OFF" 40 >/dev/null
if [ "$CASE" = "join" ]; then
  sleep 3; J=$(mark); echo "JOIN $J"
  $B "client|reconnect"
  waitlog $J "Join succeeded\|\[Client\] Exterior" 30 >/dev/null; sleep 2
  q "e6t.run(200, 0.25)" 0.5
  q "e6t.log('JOINED client gear legs shown %s | server %s | alt S %.0f C %.0f' % ([e6t._shown(d.pc('client'), g) for g in e4t.GEAR], [e6t._shown(d.pc('server'), g) for g in e4t.GEAR], e6t._alt('server'), e6t._alt('client')))" 0.5
  q "d.teleport('client', 0, -2300, -90)" 0.6
  q "d.teleport('client', -40, -2700, -90); d.set_view('client', 0, -90)" 1.5
  cap4 e6B_latejoin_climb
fi
P=$(waitlog $R "cloud deck (Punch)" 60 >/dev/null; mark)
: # stat dumphitches is already on for the session (editor| is refused in PIE)
if [ "$CASE" = "pause" ]; then
  sleep 0.8; $B "server|pause" >/dev/null; echo "PAUSED $(mark)"; sleep 1; cap4 e6C_paused_white; sleep 3
  $B "server|pause" >/dev/null; echo "UNPAUSED $(mark)"
fi
W=$(waitlog $R "The swap under the white-out" 60 >/dev/null; mark)
if [ "$CASE" = "next" ]; then N=$(mark); $B "server|MissionNext" >/dev/null; echo "NEXT $N"; fi
if [ "$CASE" = "dc" ]; then N=$(mark); $B "client|disconnect" >/dev/null; echo "DC $N"; fi
sleep 2.5; cap4 e6C_${CASE}_after_swap
sleep 4
waitlog $W "Phase 4/9: Cruise" 40 >/dev/null; sleep 6
if [ "$CASE" = "dc" ]; then
  J=$(mark); $B "client|reconnect"; waitlog $J "Join succeeded\|\[Client\] Exterior" 30 >/dev/null; sleep 3
  q "d.teleport('client', 0, -2300, -90)" 0.6; q "d.teleport('client', -40, -2700, -90); d.set_view('client', 0, -90)" 1.5
  cap4 e6C_dc_rejoined_cruise
fi
q "e6t.stop()" 0.5
$B "server|NavStatus" >/dev/null; sleep 0.8
S2=$(mark); echo "SECOND $S2"
$B "server|MissionStart Cargo"; sleep 3
q "e6t.state('second mission')" 0.5
q "e6t.log('GEAR2 rot S %s C %s' % ([round(r.roll,1) for r in e4t._gear('server')], [round(r.roll,1) for r in e4t._gear('client')]))" 0.5
q "d._lookers.clear(); d.teleport('server', 0, -2300, -90)" 0.6; q "d.teleport('server', 40, -2760, -90); d.set_view('server', 5, -80)" 0.3
q "d.teleport('client', 0, -2300, -90)" 0.6; q "d.teleport('client', -40, -2760, -90); d.set_view('client', 5, -100)" 2
cap4 e6C_${CASE}_second_mission
sleep 4
echo "== log"; tail -n +$K $LOG | grep -a "\[Nav\] Takeoff\|\[Sky\]\|booster\|Launch: \|Phase [0-9]\|E6T\] \(RUN\|EVENT\|POP\|BACK\|CLEAR\|SUM\|HITCH\|JOINED\|GEAR2\|STATE\|ERR\)\|NavStatus\|AUTO takes\|pilot left\|Pilot\b\|disconnect\|Join succeeded\|Thread Hitch\|PAUSED\|Error\|error:" | grep -av "Bridge\]\|E6T\] EVENT .* shell" | cut -c12-24,30-330 | head -80
echo "DONE $(mark)"
