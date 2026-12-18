#!/bin/bash
# F7a on Lvl_PassengerRun (PIE 2P, level already open): the pull's lean on loose cups and the hold cart, and coughs on
# standing passengers. Fresh passenger Cruise (field off, 120 s). Pours ${CUPS:-3} Gibby Fizz cups (host Use on
# PX_GibbyFizz), unsecures the cart (SetSecured false), stands everyone (PaxStand All). AUTO off, ThrusterLeft Broken,
# NavInput 35% right held 15 s: LOOSE every 2 s (cups / cart dx dy v, AWAKE). Then EngineBay Holed, three NavSputter long
# 4 s apart: [Pax] stumbles / thrown lines and PaxStatus. Shots f7ax_*.
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source flight/f7a_lib.sh
loadf7a; M0=$(mark); echo "MARK $M0"
RUN=Passenger FIELD=off lcruise; M=$(mark)
$B "server|SeatBeltSign off"; sleep 0.3
for i in $(seq 1 ${CUPS:-3}); do py "d.teleport('server', 70, -1640, 0)"; sleep 1.0
  py "p.use('server','PX_GibbyFizz')"; sleep 1.3; py "d.key('server','LeftMouseButton')"; sleep 1.0; done
py "d.teleport('server', -60, -1500, -90)"; sleep 1.5
py "import unreal; c=unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.HoldCart)[0]; c.set_secured(False); f7a.log('CART unsecured')"
$B "server|PaxStand All"; sleep 3
py "f7a.events('server'); f7a.loose_start(); f7a.loose('start')"
$B "server|NavAuto off" "server|NavInput 0 0.175 0.35 0.5" "server|ShipDamage ThrusterLeft Broken"
py "f7a.loose_watch(11, 2, 'LEAN'); f7a.track(11, 1.0, ('server',), 'XL')"
py "d.look_at('server',(140,-1500,40), keep=True)"; sleep 7; capl f7ax_lean_cart; sleep 4
py "f7a.loose('lean_end')"
$B "server|NavInput 0 0 0 0.35" "server|NavAuto on" "server|PaxStand All"; sleep 2.5
C=$(mark); $B "server|ShipDamage EngineBay Holed"; sleep 1
py "d.look_at('server',(0,-1100,120), keep=True)"
for i in 1 2 3; do $B "server|NavSputter long"; sleep 0.3; [ $i = 2 ] && capl f7ax_cough_cabin; sleep 3.7; done
$B "server|PaxStatus"; sleep 1
echo "== loose"; tail -n +$M $LOG | grep -a "LOOSE \|CART\|Fizz\|pour" | grep -av Bridge | cut -c40-400 | tail -14
echo "== roll"; tail -n +$M $LOG | grep -a "FD XL server" | sed 's/.*att/att/' | cut -c1-60 | paste - - - - | head -5
echo "== pax on coughs"; tail -n +$C $LOG | grep -a "\[Pax\]\|Engine cough #\|PaxStatus\|stumbl\|thrown\|fell\|knocked\|Tumble" | grep -av Bridge | cut -c40-260 | head -40
