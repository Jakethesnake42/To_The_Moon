#!/bin/bash
# F6e-1 tests 5-8 (client outside, clipped; a manual Cruise; TAG = lag level).
# 5) EvaJets 5, W held 7 s: sputter, then EMPTY; Space puffs. EvaJets 100; EvaUnclip: the jets cut out at once, W does
#    nothing, Space puffs; EvaOut clips back on: the jets return. 6) strip shots (JETS %, HOLD, LOW, EMPTY, TETHERED USE
#    ONLY) and the host's EvaStatus figure for the client (5 % steps). 7) the rail: Ctrl braces; inside the ship
#    Shift / Ctrl / Space don't change walking. 8) EvaJets 10, MissionStart, suit up again: JETS 100%.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e_lib.sh
loadf6e
T=${TAG:-l0}; M=$(mark); echo "MARK $M"
$B "server|p.NetShowCorrections 1" "client|p.NetShowCorrections 1" "client|ttm.Eva.JetDebug 1"
hs() { local m=$(mark); $B "server|EvaStatus server"; sleep 0.8; tail -n +$m $LOG | grep -av "Bridge" | grep -a "jets" | sed "s/.*ThePower/ThePower/" | cut -c1-200; }
cj() { ej client | grep -a "jets" | sed 's/.*ThePower/ThePower/' | cut -c1-200; }
py "f6e.put('client', 0, 350, 320, 0, 0)"; sleep 0.5; $B "client|EvaJets 100"; sleep 0.3; $B "client|EvaHold on"; sleep 3
echo "== 6 strip: JETS 100 HOLD"; cape f6e_${T}_strip_hold; cj
echo "== JetDebug shot: the host looks out of the rear door at the client (anchor cross), then the client strafes"
$B "server|ttm.Eva.JetDebug 1"; py "f6e.put('server', 0, -900, 133, 90, 0)"; sleep 1; py "d.look_at('server', (0, 350, 380), keep=True)"; sleep 1; cape f6e_${T}_jetdebug_hold
$B "client|EvaHold off"; sleep 0.3; py "d.key('client','D',1.6)"; sleep 0.9; cape f6e_${T}_jetdebug_thrust; sleep 1.5; $B "client|EvaHold on"; sleep 3; py "d._lookers.pop('server', None)"
$B "client|EvaHold off"; sleep 0.5; py "d.key('client','W',2.0)"; sleep 3; $B "client|EvaHold on"; sleep 3
echo "== 6 host's figure vs the client's own"; cj; hs
for v in 73 61 47; do $B "client|EvaJets $v"; sleep 1.2; echo "set $v: client $(cj | grep -o 'jets [0-9]*%') | host $(hs | grep -o 'jets [0-9]*%' | tail -1)"; done
$B "client|EvaJets 22"; sleep 1; echo "== 6 LOW"; cape f6e_${T}_strip_low; cj
# ---- 5) the sputter and empty
$B "client|EvaHold off"; sleep 0.3; $B "client|EvaJets 5"; sleep 1; cj
S=$(mark); py "f6e.track(8.0, 0.1, '${T}SP')"; py "d.key('client','W',7.0)"; sleep 2; cape f6e_${T}_strip_sputter; sleep 6.5
echo "== 5 sputter (speed samples, 0.1 s)"; sed -n "${S},\$p" $LOG | grep -a "\[F6E\] ${T}SP [0-9]" | sed 's/.*local ([^)]*) \([0-9]*\) .*/\1/' | tr '\n' ' '; echo
sed -n "${S},\$p" $LOG | grep -a -i "sputter\|cough\|empty\|click\|cut" | grep -av "Bridge\|F6E\|Drive" | cut -c40-220 | head -6
cj; cape f6e_${T}_strip_empty
echo "== 5 Space puffs when empty"; PM=$(mark); py "f6e.ref('client','${T}PF')"; py "d.key('client','SpaceBar',0.15)"; sleep 0.6; py "f6e.snap('${T}PF','puff +0.6s')"; cj
# ---- unclip
$B "client|EvaJets 100"; sleep 0.5; $B "client|EvaHold on"; sleep 3; $B "client|EvaHold off"; sleep 0.3
U=$(mark); $B "client|EvaUnclip"; sleep 0.3; cj; echo "== 5 unclipped: W 1.5 s"; sleep 1.5; py "f6e.ref('client','${T}UW')"; py "f6e.snap('${T}UW','before W, unclipped')"; py "d.key('client','W',1.5)"; sleep 1.6; py "f6e.snap('${T}UW','W 1.5 s unclipped')"; cape f6e_${T}_strip_tethered
py "f6e.ref('client','${T}UP')"; py "d.key('client','SpaceBar',0.15)"; sleep 0.6; py "f6e.snap('${T}UP','puff unclipped +0.6s')"; cj
sed -n "${U},\$p" $LOG | grep -a -i "unclip\|ADRIFT\|cut\|cough\|puff" | grep -av "Bridge\|F6E\|Drive" | cut -c40-200 | head -6
echo "== 5 clip back on (EvaOut)"; $B "client|EvaOut"; sleep 1; cj; py "f6e.put('client', 0, 350, 320, 0, 0)"; sleep 0.5; $B "client|EvaHold on"; sleep 3; $B "client|EvaHold off"; sleep 0.3
py "f6e.ref('client','${T}CW')"; py "d.key('client','W',1.0)"; sleep 1.5; py "f6e.snap('${T}CW','W 1 s clipped again')"; cj
# ---- 7) the rail brace
echo "== 7 rail: Ctrl braces"; py "import usetrace as u; u.put_still('client',-260,-460,0); d.look_at('client',(-233,-520,55),keep=True)"; sleep 1
py "d.key('client','LeftMouseButton',6.0)"; sleep 1.2; cj; py "d.key('client','LeftControl',2.0)"; sleep 1.0; cj; sleep 4
# ---- 8 + 7 inside) EvaJets 10, MissionStart, inside walking, suit up: 100 %
echo "== 8"; $B "client|EvaJets 10"; sleep 0.5; cj
$B "client|EvaIn"; sleep 2; $B "server|MissionStart Passenger"; sleep 3
echo "== 7 inside: walk W, W+Shift, W+Ctrl, Space (jump)"
for k in "W" "W LeftShift" "W LeftControl" "W" "W LeftControl" "W LeftShift"; do py "d.teleport('client', 60, -1900, -90)"; sleep 1.2; py "f6e.track(1.6, 0.1, '${T}IN$(echo $k | tr -d ' ')', quiet=True)"; py "[d.key('client', x, 1.5) for x in '$k'.split()]"; sleep 2; echo "INSIDE [$k] $(trk ${T}IN$(echo $k | tr -d ' '))" | cut -c1-200; done
py "d.teleport('client', 60, -1900, -90)"; sleep 1.2; py "f6e.track(1.6, 0.1, '${T}INJ', quiet=False)"; py "d.key('client','SpaceBar',0.2)"; sleep 2
echo "INSIDE [Space] z: $(grep -a "\[F6E\] ${T}INJ [0-9]" $LOG | tail -16 | sed 's/.*local (\([^)]*\)).*/\1/' | awk -F', ' '{print $3}' | tr '\n' ' ')"
$B "client|EvaSuit on"; sleep 1.5; $B "client|EvaOut"; sleep 1.5; cj
echo "== corrections whole run: $(cc $M) [$(ccl $M)]"
echo "DONE $(mark)"
