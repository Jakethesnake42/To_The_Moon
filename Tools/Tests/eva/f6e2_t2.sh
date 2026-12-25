#!/bin/bash
# F6e-2 editor test 2 (2P PIE, Lvl_PassengerRun, after f6e_go.sh: manual Cruise, client suited, outside, clipped, the hold
# vented). TAG = lag level. Sections (all by default, or ONLY="valve locker panel keys"):
#  valve:  EvaJets 10, in the hold by the valve, E held 7 s: client tank sampled ~0.6 s, the server's start/stop lines (full
#          in ~5.4 s); EvaJets 10, E 2.7 s, let go: the level stays; past the door plane: the [Ship] refusal.
#  locker: EvaJets 30 at the suit locker: prompt shot "Refill your Gibby Jets (30%)", E 4.5 s, prompt shot "Take off the space suit".
#  panel:  the client outside at EvaJets 73 / 61 / 47: shots of the host's pilot panel CREW OUTSIDE line (jets 70 / 60 / 45%).
#  keys:   floating: Shift up, Ctrl down (z speed); on the rail Ctrl braces, let go of the rail with Ctrl still held (no
#          down-thrust); Space toggles the hold (jets live); jets empty: Space puffs; inside: W, W+Shift, W+Ctrl, Space jump.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e2_lib.sh
loadf6e2
T=${TAG:-l0}; ONLY=${ONLY:-"valve locker panel keys"}; M=$(mark); echo "MARK $M"
has() { [[ " $ONLY " == *" $1 "* ]]; }
$B "server|p.NetShowCorrections 1" "client|p.NetShowCorrections 1"
tank() { st client | grep -a "ThePower" | grep -a "Client" | head -1 | grep -o "jets [0-9]*%\|jets 0% EMPTY" | head -1; }
VX=-200; VY=-485; VZ=200

if has valve; then
  echo "== VALVE"; $B "client|EvaHold off"; sleep 0.3; $B "client|EvaJets 10"; sleep 0.5
  py "f6e.put('client', -105, -485, 133, 180, 0)"; sleep 1.2; py "d.look_at('client', ($VX,$VY,$VZ), keep=True)"; sleep 0.8
  py "f6e2.use_trace('client','${T}valve')"; echo "  before $(tank) | $(st client | grep -a Client | grep -o 'outside [A-Z]*' | head -1)"
  a=$(mark); py "d.key('client','E',7.0)"; t0=$(date +%s%N)
  for i in 1 2 3 4 5 6; do sleep 0.55; capl f6e2_${T}_valve_t$i >/dev/null; echo "  shot t$i at +$(( ($(date +%s%N)-t0)/1000000 )) ms"; done
  sleep 1.5
  sed -n "$a,\$p" $LOG | grep -a "topping up\|stopped topping" | grep -av Bridge | cut -c12-24,40-200
  cape f6e2_${T}_valve_full
  echo "  corrections $(cc $a)"
  echo "-- half"; $B "client|EvaJets 10"; sleep 0.8; a=$(mark); py "d.key('client','E',2.7)"; sleep 1.2; cape f6e2_${T}_valve_filling; sleep 2.2
  py "f6e.put('client', 0, 350, 320, 0, 0)"; sleep 1.5; echo "  after letting go (stepped outside to read it) $(tank)"; sleep 1.5; echo "  +1.5 s $(tank)"
  sed -n "$a,\$p" $LOG | grep -a "topping up\|stopped topping" | grep -av Bridge | cut -c12-24,40-200
  echo "-- past the door plane"; $B "client|EvaJets 10" "client|EvaTether 30"; sleep 0.5
  py "f6e.put('client', -40, -412, 140, 180, 0)"; sleep 1.2; py "d.look_at('client', ($VX,$VY,$VZ), keep=True)"; sleep 0.8
  py "f6e2.use_trace('client','${T}outside')"; a=$(mark); py "d.key('client','E',1.5)"; sleep 0.6; cape f6e2_${T}_valve_outside; sleep 1.5
  sed -n "$a,\$p" $LOG | grep -a "topping up\|stopped topping\|Pull yourself\|refused\|\[Ship\]" | grep -av Bridge | cut -c12-24,40-200 | head -5
  echo "  tank $(tank)"
  grep -a "\[F6E2\] ${T}\(valve\|outside\) USE TRACE" $LOG | tail -2 | sed 's/<Struct [^{]*//g' | cut -c50-200
fi

if has locker; then
  echo "== LOCKER"; $B "client|EvaJets 30"; sleep 0.5
  py "f6e.put('client', -105, -1730, 133, 180, 0)"; sleep 1.2; py "d.look_at('client', (-200,-1730,130), keep=True)"; sleep 1
  cape f6e2_${T}_locker_prompt; a=$(mark); py "d.key('client','E',4.6)"; sleep 2; echo "  mid $(tank)"; sleep 3.4
  cape f6e2_${T}_locker_after; echo "  after $(tank)"
  sed -n "$a,\$p" $LOG | grep -a "refilled\|Locker\|locker" | grep -av Bridge | cut -c12-24,40-200 | head -5
  $B "client|EvaOut"; sleep 2
fi

if has panel; then
  echo "== PANEL"; py "d.teleport('server', -58, -2620, -90)"; sleep 0.5; py "p.use('server','FD_PilotSeat')"; sleep 2.5; $B "server|NavAuto off" "server|NavInput 0 0 0 0"; $B "client|EvaOut"; sleep 1.5; py "f6e.put('client', 0, 350, 320, 0, 0)"; sleep 0.5; $B "client|EvaHold on"
  for v in 73 61 47; do $B "client|EvaJets $v"; sleep 2.5; echo "  set $v: client $(tank)"; cape f6e2_${T}_panel_$v; done
fi

if has keys; then
  echo "== KEYS"; $B "client|EvaOut"; sleep 1; $B "client|EvaJets 100"; sleep 0.3
  py "f6e.put('client', 0, 350, 320, 0, 0)"; sleep 0.5; $B "client|EvaHold on"; sleep 3; $B "client|EvaHold off"; sleep 0.5
  for k in LeftShift LeftControl; do
    py "f6e.ref('client','${T}K$k')"; py "d.key('client','$k',1.0)"; sleep 1.1
    py "v=d.pawn('client').get_velocity(); f6e2.log('${T} KEY $k: client velocity z %.1f (x %.1f y %.1f)' % (v.z, v.x, v.y))"
    $B "client|EvaHold on"; sleep 3; $B "client|EvaHold off"; sleep 0.4
  done
  grep -a "\[F6E2\] ${T} KEY" $LOG | tail -2 | cut -c50-200
  echo "-- rail"; py "import usetrace as u; u.put_still('client',-260,-460,0); d.look_at('client',(-233,-520,55),keep=True)"; sleep 1
  py "d.key('client','LeftMouseButton',5.0)"; sleep 1.2; echo "  on rail: $(st client | grep -a Client | grep -o 'braced [a-z]* | move [a-z]* [A-Z0-9]*' | head -1)"
  py "d.key('client','LeftControl',6.0)"; sleep 1.0; echo "  Ctrl: $(st client | grep -a Client | grep -o 'thrust [^|]*| spool [^|]*| braced [a-z]* | move [a-z]* [A-Z0-9]*' | head -1)"
  sleep 3.2  # the rail lets go at 5 s with Ctrl still held to 7 s
  py "v=d.pawn('client').get_velocity(); f6e2.log('${T} RAIL let go, Ctrl held: velocity (%.1f, %.1f, %.1f)' % (v.x, v.y, v.z))"
  echo "  let go, Ctrl held: $(st client | grep -a Client | grep -o 'thrust [^|]*| spool [^|]*| braced [a-z]* | move [a-z]* [^|]*' | head -1)"
  sleep 1; py "v=d.pawn('client').get_velocity(); f6e2.log('${T} RAIL let go +1 s: velocity (%.1f, %.1f, %.1f)' % (v.x, v.y, v.z))"
  grep -a "\[F6E2\] ${T} RAIL" $LOG | tail -2 | cut -c50-200; sleep 1
  echo "-- Space"; py "f6e.put('client', 0, 350, 320, 0, 0)"; sleep 0.5; $B "client|EvaHold off"; sleep 0.5
  py "d.key('client','SpaceBar',0.15)"; sleep 0.8; echo "  Space 1: $(st client | grep -a Client | grep -o 'puffs [0-9/]* | jets [^|]*| hold [^|]*' | head -1)"
  py "d.key('client','SpaceBar',0.15)"; sleep 0.8; echo "  Space 2: $(st client | grep -a Client | grep -o 'puffs [0-9/]* | jets [^|]*| hold [^|]*' | head -1)"
  $B "client|EvaJets 0"; sleep 0.8; py "d.key('client','SpaceBar',0.15)"; sleep 0.8; echo "  empty, Space: $(st client | grep -a Client | grep -o 'puffs [0-9/]* | jets [^|]*| hold [^|]*' | head -1)"
  echo "-- inside"; $B "client|EvaIn"; sleep 2
  for k in "W" "W LeftShift" "W LeftControl"; do py "d.teleport('client', 60, -1900, -90)"; sleep 1.2; py "f6e.track(1.6, 0.1, '${T}IN$(echo $k | tr -d ' ')', quiet=True)"; py "[d.key('client', x, 1.5) for x in '$k'.split()]"; sleep 2; echo "  INSIDE [$k] $(trk ${T}IN$(echo $k | tr -d ' '))" | cut -c1-120; done
  py "d.teleport('client', 60, -1900, -90)"; sleep 1.2; py "f6e.track(1.6, 0.1, '${T}INJ', quiet=False)"; py "d.key('client','SpaceBar',0.2)"; sleep 2
  echo "  INSIDE [Space] z: $(grep -a "\[F6E\] ${T}INJ [0-9]" $LOG | tail -16 | sed 's/.*local (\([^)]*\)).*/\1/' | awk -F', ' '{print $3}' | tr '\n' ' ')"
  echo "  runtime-actions log lines this session: $(grep -ac 'EVA input from runtime actions' $LOG)"
fi
echo "corrections whole run: $(cc $M) [$(ccl $M)]"
echo "DONE $(mark)"
