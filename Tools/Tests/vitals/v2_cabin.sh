#!/bin/bash
# Stage 17 V2 carry into the cabin (2P/3P PIE, Lvl_PassengerRun, mission in Flight, the host suited): the host opens the
# inner door, an EventBlowout leaves the cabin drafted (the client stays down), the client is blacked out in the cabin
# aisle and lifted, then the host walks the body forward: E on passenger P-01 ("Your hands are full."), the port jump
# seat and the pilot seat (both refused while carrying). Shots v2_cab_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/v2_lib.sh
source $SH2/names.sh
M=$(mark); echo "MARK $M"
$B "server|Revive $C"; sleep 2; $B "server|EvaCycle close force"; sleep 2
py "d.teleport('server',0,-1720,90)"; sleep 1; py "d.look_at('server',(0,-1643,140))"; sleep 0.3; rend Server; py "f5.press('server','E',2.6,0.0)"; sleep 3.4
py "d.teleport('server',0,-2300,90); d.teleport('client',0,-2200,90)"; sleep 1.5
$B "server|EventBlowout"; sleep 8
m=$(mark); $B "server|EvaStatus" "server|Vitals $C"; sleep 0.8; tail -n +$m $LOG | grep -a "Airlock EvaAirlock\|hold: Hold" | grep -av Bridge | cut -c60-220 | head -2
py "d.teleport('client',0,-1950,90); d.teleport('server',-20,-2040,70)"; sleep 2
$B "server|Blackout $C"; sleep 2.2; lift || exit 1
py "d.walk('server', -20, -1850, look='forward', timeout=4)"; sleep 2.5
py "d.look_at('server', (-110,-1847,105))"; sleep 0.2; rend Server
m=$(mark); py "d.key('server','E',0.25)"; sleep 1.2; tail -n +$m $LOG | grep -a "(to \|Use begin" | grep -av Bridge | cut -c40-200 | head -2; cap2 v2_cab_passenger >/dev/null
py "d.walk('server', -40, -2330, look='forward', timeout=6)"; sleep 5
m=$(mark); py "p.use('server','JS_JumpSeat_Port')"; sleep 1.5; tail -n +$m $LOG | grep -a "Use begin\|sits\|crewmate" | grep -av Bridge | cut -c40-220 | head -2; cap2 v2_cab_jumpseat >/dev/null
py "d.walk('server', -58, -2600, look='forward', timeout=4)"; sleep 3
m=$(mark); py "p.use('server','FD_PilotSeat')"; sleep 1.5; tail -n +$m $LOG | grep -a "Use begin\|sits\|crewmate" | grep -av Bridge | cut -c40-220 | head -2; cap2 v2_cab_pilot >/dev/null
tail -n +$M $LOG | grep -a "lifts\|off .*shoulder\|clock\|DIED\|woke" | grep -av Bridge | cut -c12-24,40-200 | tail -6
