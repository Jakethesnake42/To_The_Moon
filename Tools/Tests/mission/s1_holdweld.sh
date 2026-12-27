#!/bin/bash
# Switch-on S1 4.2 (editor-operator): Lvl_PassengerRun's hold hole and popped tie-down, fixed in two-player PIE.
#   bash s1_holdweld.sh <holder> <welder> [tag]
# ShipHit CargoHold heavy holes the hold and pops tie-down L3 (DZ_Hold's D-ring at (-80,-1250)). The holder takes a plate
# off the repair locker's rack, walks it to the hole (a teleport snags it too) and holds it there; the welder takes the locker's own welder (on its 9 m cable, not a
# RepairGive one), WALKS it to the hole (a teleport snags the cable) and welds; then the holder bolts L3 with the hold's
# wrench. Scripted presses in an unfocused PIE window miss, so each grab renders the window first and retries.
# PIE running on Lvl_PassengerRun with the test paths (repairs too) on sys.path.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/reward/r2c_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mission/s123_lib.sh
rend() { powershell -NoProfile -ExecutionPolicy Bypass -File "C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/burst_capture.ps1" -OutDir "C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/S123/rend" -Prefix r -Count 1 -Match "$1" >/dev/null; }
win() { [ "$1" == server ] && echo Server || echo Client; }
# grabr <who> <python expr for the tool> <name in the Grab line>
grabr() { local m i; for i in 1 2 3 4; do m=$(mark); r2py "import f5; f5.aim('$1', $2)"; sleep 0.3; rend $(win $1); r2py "d.key('$1','LeftMouseButton',0.15)"; sleep 1.2
  if since $m "grabbed $3" | grep -q .; then echo "GRAB $3 ok try $i"; return 0; fi; done; echo "GRAB $3 failed"; return 1; }
H=${1:-client}; W=${2:-server}; T=${3:-hw}
M=$(mark); echo "MARK $M"
$B "server|MissionStart cargo"; sleep 3
r2py "d._lookers.clear(); d.teleport('server',0,-1000,90); d.teleport('client',40,-1000,90)"; sleep 1
$B "server|ShipHit CargoHold heavy"; sleep 2
$B "server|ShipDamage CargoHold Holed"; sleep 1
r2py "d.teleport('$H',-100,-2290,180)"; sleep 1.2
grabr $H "f5.tools('server','PatchPlate')[0]" PatchPlateTool
r2py "d._lookers.clear(); d.walk('$H',0,-2290,look='forward',timeout=4)"; sleep 3
r2py "d.walk('$H',0,-1500,look='forward',timeout=10)"; sleep 8.5
r2py "d.walk('$H',-92,-1500,look='forward',timeout=4)"; sleep 3; r2py "d.stop('$H')"
r2py "import f5; f5.aim('$H','CargoHold')"; sleep 2.5
r2py "d._lookers.clear(); d.teleport('$W',-110,-2230,180)"; sleep 1.2
grabr $W "f5.tools('server','Welder')[0]" WelderTool
r2py "d._lookers.clear(); d.walk('$W',0,-2230,look='forward',timeout=4)"; sleep 3
r2py "d.walk('$W',0,-1480,look='forward',timeout=10)"; sleep 8.5
r2py "d.walk('$W',-100,-1440,look='forward',timeout=4)"; sleep 3; r2py "d.stop('$W')"
r2py "import f5; f5.aim('$W','CargoHold')"; sleep 0.5
$B "server|RepairStatus server"; sleep 0.5
rend $(win $W); r2py "d.key('$W','E',12)"; sleep 5; sc ${T}_midweld; sleep 8.5
$B "server|RepairStatus server"; sleep 0.5
r2py "d._lookers.clear(); d.teleport('$H',-120,-834,180)"; sleep 1.2
grabr $H "[t for t in f5.tools('server','Wrench') if t.get_actor_location().y > -2000][0]" WrenchTool
r2py "import pf_driver as p; p.go('$H','PF_TieDown_L3')"; sleep 1.2
r2py "import pf_driver as p; p.use('$H','PF_TieDown_L3',3.5)"; sleep 4.5
r2py "d._lookers.clear(); d.teleport('$H',0,-1100,180)"; sleep 1; r2py "d.look_at('$H',(-80,-1250,35),keep=True)"; sleep 1.2; sc ${T}_bolted
$B "server|RepairStatus server"; sleep 1
since $M "\[Repair\]|GRAB|Welder:|cable|tie-down|Tie-down|rail|Rail|popped|Popped|bolt|Holed|Patched|refused|grabbed|slipped" | grep -v "back on its hook\|tuning" | cut -c40-260 | grep -v "^$" | head -60
