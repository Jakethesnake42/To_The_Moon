#!/bin/bash
# Stage 12 art screenshots (2-player PIE, Lvl_PassengerRun) into Saved/Screenshots/Stage12:
#  call lamps lit (colour + greyscale), galley with dispenser and a cup, seat belt switch plate, passenger face + want.
# Also checks the call ding on both machines (au.Debug.ListWaves right after the lamp lights).
cd $(dirname $0); source s12_lib.sh
OUT=/c/Users/Mulli/Projects/To_the_Moon/Saved/Screenshots/Stage12; mkdir -p $OUT
SH=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Passengers
shot() { ../px_cap.sh "s12art_$1" >/dev/null; cp $SH/s12art_$1_$2.png $OUT/$1.png; echo "$OUT/$1.png"; }
M=$(mark)
loads12
$B "server|MissionStart Passenger"; sleep 2
$B "server|PaxAboard All"; sleep 2
for id in P-01 P-02 P-03 P-04; do $B "server|PaxSeat $id"; sleep 0.4; done
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|LaunchNow"; sleep 20
$B "server|SeatBeltSign off"; sleep 0.5
$B "server|PaxWant P-03 Stretch" "server|PaxWant P-04 Stretch"; sleep 0.5
$B "server|PaxMood P-02 30"; $B "server|PaxWant P-02 Drink"; $B "server|PaxMood P-01 88"; sleep 0.5
# switch plate close-up (sign off: arm on OFF, repeater dark), then on
py "d.teleport('client',30,-1385,-90)"; sleep 1.3
py "d.look_at('client',(20,-1462,139))"; sleep 1; shot switch_plate_off client1
$B "server|SeatBeltSign on"; sleep 1; shot switch_plate_on client1
$B "server|SeatBeltSign off"; sleep 0.5
# passenger face + want bubble (P-02 Upset, wants a drink)
py "d.teleport('client',-20,-960,-90)"; sleep 1.3
py "d.look_at('client',(100,-1150,190))"; sleep 1; shot passenger_face_want client1
# galley: host pours, the cup is set on the counter; client looks at the dispenser
py "d.teleport('server',80,-800,0)"; sleep 1.2
py "p.use('server','PX_GibbyFizz')"; sleep 1.2
py "d.key('server','LeftMouseButton')"; sleep 0.8
py "c=unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.PaperCup)[0]; c.set_actor_location(unreal.Vector(150,-768,134), False, True)"; sleep 0.5
py "d.teleport('server',-150,-1000,90); d.teleport('client',20,-690,-90)"; sleep 1.5
py "d.look_at('client',(165,-800,115))"; sleep 1.5; shot galley_dispenser_cup client1
# call lamps: wait for the two Stretch wants to ring (30 s after the want)
for i in $(seq 1 40); do tail -n +$M $LOG | grep -q "Dr. Ambrose Fitch presses the call button" && break; sleep 0.5; done
$B "server|au.Debug.ListWaves" "client|au.Debug.ListWaves"; sleep 0.5
py "d.teleport('client',0,-860,-90)"; sleep 1.3
py "d.look_at('client',(0,-1060,150)); s12.lamps('art')"; sleep 1; shot call_lamps_lit client1
python - <<PY
from PIL import Image
im = Image.open('C:/Users/Mulli/Projects/To_the_Moon/Saved/Screenshots/Stage12/call_lamps_lit.png').convert('L')
im.save('C:/Users/Mulli/Projects/To_the_Moon/Saved/Screenshots/Stage12/call_lamps_lit_grey.png')
PY
echo "$OUT/call_lamps_lit_grey.png"
tail -n +$M $LOG | grep -a "call button\|Total:\|SFX_FullDing\|LAMPS\|^ \(server\|client\): 1A" | cut -c1-200
