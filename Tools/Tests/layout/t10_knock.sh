#!/bin/bash
# Layout (e) on Lvl_PassengerRun: the crew shuts the cockpit door; a passenger at the cabin side of the shut door knocks
# ("[Deck] ... knocks", knock SFX multicast); the door open -> no knock. Lag on.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
loadlt; py "import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers'); import px"
PX="$P, px"
M=$(mark); echo "MARK $M"
$B "server|MissionStart Passenger"; sleep 1.5; $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 3
py "d.teleport('server',60,-2080,-90)"; sleep 1.5
py "p.use('server','FD_CockpitDoor')"; sleep 2.5
echo "K1 shut $(mark)"; $B "@py|$PX; px.place('P-01',0,-2140,125,-90)"; sleep 1
py "d.teleport('server',90,-1900,-110); d.teleport('client',-90,-1900,-70)"; sleep 1.5; py "d.look_at('server',(0.0,-2150.0,160.0)); d.look_at('client',(0.0,-2150.0,160.0))"; sleep 3; capl t10_knock
sleep 6
echo "K2 open $(mark)"; py "d.teleport('server',60,-2080,-90)"; sleep 1.5; py "p.use('server','FD_CockpitDoor')"; sleep 2.5; $B "@py|$PX; px.place('P-01',0,-2140,125,-90)"; sleep 8
since $M "Cockpit door\|knocks\|^K[12]\|placed\|P-01" | grep -v "Bridge" | cut -c30-230 | head -30
echo "CORR $(corr $M)"
