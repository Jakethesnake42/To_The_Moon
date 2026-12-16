#!/bin/bash
# Stage 12 art re-shoot (art-director Review 2), 2-player PIE in Lvl_PassengerRun, into Saved/Screenshots/Stage12
# (colour + _grey for each): switch_plate_on (Cruise, sign lit), passenger_face_want (client) + _host,
# galley_cup_floor (a poured cup on the floor among bags), face_want_10m, aisle_front (from the cockpit end, two lamps lit),
# call_lamps_lit (rear view, two lamps lit). Usage: s12r_shots.sh
cd $(dirname $0); source s12_lib.sh
P="$P, s12r"
OUT=/c/Users/Mulli/Projects/To_the_Moon/Saved/Screenshots/Stage12; mkdir -p $OUT
SH=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Passengers
# shot <name> <server|client1>: capture both windows, keep one, plus a greyscale copy
shot() { ../px_cap.sh "s12r_$1" >/dev/null; cp $SH/s12r_$1_$2.png $OUT/$1.png
  python -c "from PIL import Image; Image.open('$(cygpath -m $OUT)/$1.png').convert('L').save('$(cygpath -m $OUT)/$1_grey.png')"; echo "$OUT/$1.png (+_grey)"; }
M=$(mark)
loads12; $B "@py|import importlib, s12r; importlib.reload(s12r)"; sleep 0.5
$B "server|MissionStart Passenger"; sleep 2
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|LaunchNow"
for i in $(seq 1 60); do tail -n +$M $LOG | grep -aq "Phase 5/10: Cruise" && break; sleep 0.5; done
# 1) switch plate with the cabin sign lit (Cruise)
$B "server|SeatBeltSign on"; sleep 0.5
py "d.teleport('client',30,-1385,-90)"; sleep 1.3
py "d.look_at('client',(20,-1462,139)); s12.switch('shot on')"; sleep 1; shot switch_plate_on client1
$B "server|SeatBeltSign off"; sleep 0.5
$B "server|PaxWant P-03 Stretch" "server|PaxWant P-04 Stretch"; sleep 0.5
W=$(mark)
$B "server|PaxMood P-02 30"; $B "server|PaxWant P-02 Drink"; $B "server|PaxMood P-01 88"; sleep 0.5
# 2) passenger face + want bubble (P-02 Upset, wants a drink), client and host views
py "d.teleport('client',-20,-960,-90); d.teleport('server',-75,-900,-90)"; sleep 1.3
py "d.look_at('client',(100,-1150,190)); d.look_at('server',(100,-1150,190)); s12r.sizes('shot')"; sleep 1
../px_cap.sh s12r_passenger_face_want >/dev/null
cp $SH/s12r_passenger_face_want_client1.png $OUT/passenger_face_want.png; cp $SH/s12r_passenger_face_want_server.png $OUT/passenger_face_want_host.png
for f in passenger_face_want passenger_face_want_host; do python -c "from PIL import Image; Image.open('$(cygpath -m $OUT)/$f.png').convert('L').save('$(cygpath -m $OUT)/${f}_grey.png')"; echo "$OUT/$f.png (+_grey)"; done
# 3) a poured cup on the floor among bags (aisle by the galley)
py "d.teleport('server',80,-800,0)"; sleep 1.2
py "p.use('server','PX_GibbyFizz')"; sleep 1.2
py "d.key('server','LeftMouseButton')"; sleep 0.8
py "d.teleport('server',-60,-1300,90)"; sleep 0.5
py "px.bag_place('Suitcase',-45,-700,60); px.bag_place('Duffel',45,-665,60)" ; sleep 0.3
py "c=unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.PaperCup)[0]; c.set_actor_location_and_rotation(unreal.Vector(5,-735,45), unreal.Rotator(roll=90,pitch=0,yaw=30), False, True)"; sleep 2
py "d.teleport('client',0,-560,-90)"; sleep 1.3
py "d.look_at('client',(0,-705,40)); s12.cups('floor shot')"; sleep 1.2; shot galley_cup_floor client1
# 4) face + want at about 10 m: P-01 stands at the front of the aisle wanting a drink, client 10 m back
$B "server|PaxUnbelt P-01"; sleep 0.4; $B "server|PaxStand P-01"; sleep 1.5
py "px.place('P-01',0,-1390,125,90)"; sleep 0.3
$B "server|PaxWant P-01 Drink"; sleep 0.5
py "d.teleport('client',0,-395,-90)"; sleep 1.3
py "d.look_at('client',(0,-1390,215)); s12.mood('10m',('P-01',))"; sleep 1.2; shot face_want_10m client1
# 5) lamps: wait for the Stretch wants to ring (30 s after the want)
for i in $(seq 1 60); do tail -n +$W $LOG | grep -q "Dr. Ambrose Fitch presses the call button" && break; sleep 0.5; done
$B "server|au.Debug.ListWaves" "client|au.Debug.ListWaves"; sleep 0.3
py "d.teleport('client',0,-860,-90)"; sleep 1.3
py "d.look_at('client',(0,-1060,150)); s12.lamps('rear')"; sleep 1; shot call_lamps_lit client1
py "d.teleport('client',0,-1370,90)"; sleep 1.3
py "d.look_at('client',(0,-900,140)); s12.lamps('front')"; sleep 1; shot aisle_front client1
tail -n +$M $LOG | grep -a "call button\|Total:\|SFX_\|LAMPS\|SWITCH\|^ \(server\|client\)\|^  P-0\|CUPS\|cups\|SIZES\|bag \|placed" | cut -c1-200
