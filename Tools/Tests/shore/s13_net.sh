#!/bin/bash
# Stage 13 two-player and network checks: fresh shore leave at Net PktLag 100 / PktLoss 2; late join in free time;
# both players press the horn at once; both grab the same Stubborn passenger; the client leads a Stubborn passenger
# from the lounge through the rear door (server vs client positions sampled); then 200 / 2 and a second lead.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_lib.sh
T=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests
M0=$(mark)
$B "server|MissionStart Passenger"; sleep 1.5; $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
$B "server|MissionJump ShoreLeave"; sleep 2
waitlog $M0 "free time starts" 60 >/dev/null; sleep 1; $B "server|PaxAshore All"; sleep 2
bash $T/net_lag.sh 100 2; echo "LAG 100/2"
# late join in free time
ML=$(mark); $B "client|reconnect"; sleep 14; loads13 >/dev/null 2>&1
py "s13.vis('client','rejoin'); s13.paxpos('client','rejoin'); s13.paxpos('server','rejoin')"; sleep 1
echo "--- late join"; tail -n +$ML $LOG | grep -a "VIS rejoin\|PAXPOS rejoin\|\[PA\]\|SFX_ShoreHorn\|Exterior" | grep -av Bridge | cut -c40-330
snd client rejoin
py "d.teleport('client',-20,-440,90); d.look_at('client',(-140,-140,175), keep=True)"; sleep 2; capl s13_net_rejoin_post
# both press the horn at once
$B "server|PaxBehaviour All Back"; $B "server|PaxBehaviour P-02 Stubborn"; $B "server|PaxBehaviour P-03 Stubborn"; sleep 0.5
py "d._lookers.clear(); d.teleport('server',-60,-80,-110); d.teleport('client',-250,-130,-20)"; sleep 1.2
MH=$(mark); py "p.use('server','PX_ShoreLeavePost',0.2); p.use('client','PX_ShoreLeavePost',0.2)"; sleep 3
echo "--- horn race"; tail -n +$MH $LOG | grep -a "RECALL HORN\|Use begin\|refused\|Recall horn\|\[PA\]" | grep -av Bridge | cut -c30-230
snd client horn; snd server horn
sleep 4; ss
# both grab the same stubborn passenger
MG=$(mark)
py "px.face('server','P-02',100,(1,0)); px.face('client','P-02',100,(0,1))"; sleep 1.2
py "px.aim('server','P-02',20); px.aim('client','P-02',20)"; sleep 0.6
py "d.key('server','LeftMouseButton'); d.key('client','LeftMouseButton')"; sleep 1.5
echo "--- grab race"; tail -n +$MG $LOG | grep -a "Vandersnoot\|carry mode\|refus\|already" | grep -av "Bridge\|PaxShore" | cut -c30-230
