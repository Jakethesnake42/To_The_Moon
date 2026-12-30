# Pillbox P1 PIE helpers (editor-operator). Source after reward/r2c_lib.sh and mission/s123_lib.sh.
#   pbsnap <tag>             pb.snap on every machine
#   rendw <server|client>    render that PIE window (scripted key presses in an unfocused window miss otherwise)
#   cord <who> [tries]       stand under the hatch, look at the pull cord, tap E (a real Use trace) until the log shows
#                            the gunner seated or a refusal; prints the line
#   pbwatch <tag> <secs>     bubble yaw / barrel pitch per frame on every machine
rendw() { powershell -NoProfile -ExecutionPolicy Bypass -File "C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/burst_capture.ps1" -OutDir "C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/S123/rend" -Prefix r -Count 1 -Match "$([ "$1" == server ] && echo Server || echo Client)" >/dev/null; }
pbsnap() { local m=$(mark); r2py "import importlib, pb_pie as pb; importlib.reload(pb); pb.snap('$1')"; sleep 1.2; tail -n +$m $LOG | grep -a "\[PB\] $1 " | sed "s/shown \[[^]]*\]/shown(n)/; s/col [A-Z_]*: [0-9]>/col/" | cut -c46-400; }
pbwatch() { r2py "import importlib, pb_pie as pb; importlib.reload(pb); pb.watch('$1', $2)"; }
cord() { local who=$1 n=${2:-4} m i x=${3:-0} y=${4:--1960}
  r2py "d._movers.clear(); d._lookers.clear(); import s5_body as s5, unreal; c=s5.body_on('server', s5._name('$who')); c.set_actor_location(unreal.Vector($x,$y,133), False, True)"; sleep 1.0
  r2py "import pb_pie as pb; d.look_at('$who', tuple(pb.cord_point('server').to_tuple()), keep=True)"; sleep 1.0
  for i in $(seq 1 $n); do m=$(mark); rendw $who; r2py "d.key('$who','E',0.2)"; sleep 1.6
    if since $m "seated|Seated|occupied|refused|Refused|mans|manned" | grep -q .; then r2py "d._lookers.pop('$who', None)"; echo "CORD $who try $i: $(since $m "seated|Seated|occupied|refused|Refused|mans|manned" | head -2 | cut -c40-220 | tr '\n' '|')"; return 0; fi
  done; r2py "d._lookers.pop('$who', None)"; echo "CORD $who: nothing after $n tries"; return 1; }
# pbstart [n]: TestSaves 1, PIE with n players at 960x540, bridge paths, driver, cargo mission, pillbox forced on
pbstart() { $B "editor|ttm.Company.TestSaves 1"; sleep 1; piew ${1:-2} 960 540
  $B "@py|exec(open('C:/Users/Mulli/AppData/Local/Temp/claude/s/261878878777/scratchpad/sign1.py').read().split('w=')[0]); import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight')"; sleep 0.5
  r2py "d.install()"; sleep 1; $B "server|MissionStart cargo"; sleep 3; $B "server|ttm.Upgrade.Force pillbox on"; sleep 2; }
# pbquick: a new cargo run, everything loaded and signed, LaunchNow from Pre-flight Checks (skips the taxi, no skipped checks)
pbquick() { $B "server|MissionStart Cargo"; sleep 2; r2py "d._lookers.clear(); d._movers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1500,-90)"; sleep 1
  $B "server|CargoToHold All"; sleep 1.5; $B "server|ReadyToLaunch"; sleep 2; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"; sleep 3; }
