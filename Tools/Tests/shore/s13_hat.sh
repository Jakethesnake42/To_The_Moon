#!/bin/bash
# Stage 13 hat trip: HatChance 1 on DA_Mission_Passenger in memory (put back to 0.1 at the end; re-save the DA after PIE),
# a fresh shore leave, all forced Back, horn: each who comes back alone turns round once ("I left my hat ...").
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_lib.sh
py "import unreal; da=unreal.load_asset('/Game/Passengers/DA_Mission_Passenger'); t=da.get_editor_property('passenger_tuning'); t.set_editor_property('hat_chance',1.0); da.set_editor_property('passenger_tuning',t); s13.log('HAT %s' % da.get_editor_property('passenger_tuning').get_editor_property('hat_chance'))"
M0=$(mark)
$B "server|MissionStart Passenger"; sleep 1.5; $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2
$B "server|MissionJump ShoreLeave"; sleep 2
waitlog $M0 "free time starts" 60 >/dev/null; sleep 2; $B "server|PaxAshore All"; sleep 3
$B "server|PaxBehaviour All Back"; $B "server|PaxBehaviour P-04 Stubborn"; sleep 0.5; $B "server|ShoreHorn"; sleep 1
py "s13.paxtrack(60,2.0,'HB')"; waitlog $M0 "my hat\|hat at\|forgot" 60 >/dev/null; sleep 25; $B "server|PaxToShip P-04"; waitlog $M0 "All aboard!" 120 >/dev/null
sleep 2
py "import unreal; da=unreal.load_asset('/Game/Passengers/DA_Mission_Passenger'); t=da.get_editor_property('passenger_tuning'); t.set_editor_property('hat_chance',0.1); da.set_editor_property('passenger_tuning',t); s13.log('HAT reset %s' % da.get_editor_property('passenger_tuning').get_editor_property('hat_chance'))"
sleep 1
tail -n +$M0 $LOG | grep -a "HAT\|hat\|sat in\|All aboard\|Phase\|stuck" | grep -av "Bridge\|PaxShore\|chat" | cut -c40-220 | head -40
