#!/bin/bash
# Test C (ship motion) on Lvl_CargoRun: pf_testC.sh TAG [part...]; parts: shake strapped draft kick hold cart reset.
# Run net_lag.sh first for the lagged pass. Track lines: "[PF] TRK" / "[PF] TRACK END".
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh
P="import pf_driver as p, cargo_driver as d"; TAG=$1; shift; PARTS=${*:-shake strapped draft kick hold cart reset}
setup() {  # loose crates in the hold, door shut (not latched), players standing in the hold
  $S/preflight/pf_setup.sh
  $B "@py|$P; p.go('server','PF_DoorButton_Inside')"; sleep 0.8
  $B "@py|$P; p.use('server','PF_DoorButton_Inside',0.2)"; sleep 2.2
  $B "@py|$P; d.stop('server'); d.teleport('server',0,-800,-90); d.teleport('client',0,-1100,90)"; sleep 1.5
}
for part in $PARTS; do case $part in
shake)  setup
  $B "@py|$P; d.set_view('server',-20,-90); d.set_view('client',-20,90)"; sleep 0.3
  $B "@py|$P; p.track(17,0.5,tag='$TAG shake x1')" "server|ShipShake"; sleep 5
  $S/cap_pie.sh pf1_C01_shake_${TAG} >/dev/null; sleep 13 ;;
strapped) setup
  $B "@py|$P; d.teleport('server',-15,-990)"; sleep 0.8
  $B "@py|$P; p.use('server','PF_TieDown_R2',1.8)"; sleep 2.4
  $B "@py|$P; d.stop('server'); d.teleport('server',15,-1210)"; sleep 0.8
  $B "@py|$P; p.use('server','PF_TieDown_L3',1.8)"; sleep 2.4
  $B "@py|$P; d.stop('server'); d.teleport('server',0,-800,-90); d.teleport('client',0,-1100,90)"; sleep 1
  $B "@py|$P; d.set_view('server',-25,-100); d.set_view('client',-25,-60)"; sleep 0.3
  $B "@py|$P; p.track(17,0.5,tag='$TAG strapped C-02 C-03, shake x2')" "server|ShipShake 2"; sleep 6
  $S/cap_pie.sh pf1_C02_strapped_shake2_${TAG} >/dev/null; sleep 12 ;;
draft) setup
  $B "@py|$P; p.go('server','PF_DoorButton_Inside')"; sleep 0.8
  $B "@py|$P; p.use('server','PF_DoorButton_Inside',0.2)"; sleep 2.2
  $B "@py|$P; d.stop('server'); d.teleport('server',0,-800,-90)"; sleep 0.5
  $B "@py|$P; p.track(9,0.5,tag='$TAG draft burst then stop')" "server|ShipDraft"; sleep 6
  $B "server|ShipStop"; sleep 4 ;;
kick) setup
  $B "@py|$P; p.track(6,0.5,tag='$TAG kick')" "server|ShipKick"; sleep 7 ;;
hold) setup
  $B "@py|$P; d.teleport('client',-60,-650,180)"; sleep 0.8
  $B "@py|$P; d.look_at('client','C-01')"; sleep 0.4
  $B "@py|$P; d.key('client','LeftMouseButton',hold=0.2)"; sleep 1.5
  $B "@py|$P; d.set_view('client',-10,90)"; sleep 0.5
  $B "@py|$P; p.track(15,0.25,ids=('C-01',),tag='$TAG client holds C-01 in shake')" "server|ShipShake"; sleep 16
  $B "@py|$P; d.dump('after hold shake')"; sleep 0.5 ;;
cart) setup   # push the cart toward the nose (room to roll); host out of the way
  $B "@py|$P; p.place('CART',0,-800,90); d.teleport('client',0,-480,-90); d.teleport('server',150,-1100,90)"; sleep 1.5
  $B "@py|$P; d.set_view('client',-10,-90)"; sleep 0.3
  $B "@py|$P; p.track(6,0.25,ids=('CART',),tag='$TAG cart shove toward nose'); d.walk('client',0,-820,look='forward',timeout=2.0)"; sleep 7 ;;
reset) setup
  $B "server|ShipShake"; sleep 3
  $B "server|MissionStart Cargo"; sleep 0.5
  $B "@py|$P; p.track(2,0.5,ids=('CART',),tag='$TAG MissionStart mid-shake')"; sleep 3 ;;
esac; done
