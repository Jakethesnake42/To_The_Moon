#!/bin/bash
# R3 set-down self-latch trials, 2-player PIE in Lvl_CargoRun at Boarding with the Quick-Ratchet forced on.
# Source after r2c_lib.sh:  source .../reward/r3_latch.sh;  trial <gentle|chest|throw|shove|held|stack> [who=client]
# Each trial: MissionStart, <who> grabs C-01 outside, carries it into the hold beside PF_TieDown_L2, then:
#   gentle  look down 50 deg and let go (a set-down)          -> latches after 0.75 s at rest, dip (sound) on both machines
#   chest   look up 15 deg and let go (a drop from chest height) -> no latch (lands over 350 cm/s)
#   throw   look down and throw (right mouse)                  -> no latch
#   shove   gentle, then walk into it at once                  -> no latch (walked into)
#   held    look down, crate on the floor, keep holding 3 s    -> no latch
#   pitch   let go at view pitch $PITCH (0 = looking ahead) to find where set-downs stop
#   stack   gentle-latch C-02 first, then set C-01 down on it  -> no latch (rests on other cargo)
# Prints the log lines that matter: set-down marks, strapped, on-cargo refusals, DIP lines from r3.dip_watch.
R3PY="import importlib, r3; importlib.reload(r3)"
_carry() { # _carry <who> <crate> <x> <y>   (C-01 is taken from the west, C-02 from the north: C-01 blocks it from the west)
  local w=$1 c=$2
  if [ "$c" == "C-02" ]; then r2py "d._lookers.clear(); d.teleport('$w',-100,170,-90)"; else r2py "d._lookers.clear(); d.teleport('$w',-420,40,0)"; fi; sleep 1.2
  r2py "d.look_at('$w','$c')"; sleep 0.5
  r2py "d.key('$w','LeftMouseButton')"; sleep 1.2
  r2py "d._lookers.clear(); d.walk('$w',0,-250,look='forward',timeout=6)"; sleep 5
  r2py "d.walk('$w',$3,$4,look='forward',timeout=8)"; sleep 6.5
  r2py "d.stop('$w'); d.set_view('$w',-50,270)"; sleep 1.5
}
trial() {
  local mode=$1 w=${2:-client}
  $B "server|MissionStart cargo"; sleep 3
  r2py "d.teleport('server',0,-1500,90)"; sleep 0.5
  if [ "$mode" == "stack" ]; then
    _carry $w C-02 -20 -880; r2py "d.key('$w','LeftMouseButton')"; sleep 2.5
    r2py "d.walk('$w',0,-500,look='forward',timeout=4)"; sleep 3
  fi
  local M=$(wc -l < $LOG)
  r2py "$R3PY; r3.dip_watch(30)"; sleep 0.2
  case $mode in
    stack) _carry $w C-01 -20 ${STACKY:--860}; r2py "d.set_view('$w',${STACKP:--8},270)"; sleep 1; r2py "$R3PY; r3.crate_at('C-01')"; sleep 0.3; r2py "d.key('$w','LeftMouseButton')"; sleep 4 ;;
    gentle) _carry $w C-01 -20 -880; r2py "d.key('$w','LeftMouseButton')"; sleep 4 ;;
    chest) _carry $w C-01 -20 -880; r2py "d.set_view('$w',15,270)"; sleep 1.2; r2py "d.key('$w','LeftMouseButton')"; sleep 4 ;;
    pitch) _carry $w C-01 -20 -880; r2py "d.set_view('$w',${PITCH:-0},270)"; sleep 1.2; r2py "$R3PY; r3.crate_at('C-01')"; sleep 0.3; r2py "d.key('$w','LeftMouseButton')"; sleep 4 ;;   # let go at view pitch PITCH
    throw) _carry $w C-01 -20 -880; r2py "d.key('$w','RightMouseButton')"; sleep 4 ;;
    shove) _carry $w C-01 -20 -880; r2py "d.key('$w','LeftMouseButton')"; sleep 0.25; r2py "d.walk('$w',-20,-1150,look='forward',timeout=1.5)"; sleep 4 ;;
    held) _carry $w C-01 -20 -880; r2py "d.set_view('$w',-70,270)"; sleep 3.5; r2py "$R3PY; r3.crate_at('C-01')"; sleep 0.5 ;;   # still held: the next MissionStart resets it
  esac
  r2py "$R3PY; r3.crate_at('C-01')"; sleep 0.5
  echo "== trial $mode ($w)"
  tail -n +$M $LOG | grep -aE "set-down|strapped|rests on other cargo|\] DIP [ 0-9]|CRATE|grabbed BP_Crate|released BP_Crate|threw|thrown" | grep -v "Bridge\|Cmd:" | cut -c12-300
}
