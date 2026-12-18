#!/bin/bash
# Stage 13 cargo regression (PIE 2P, Lvl_CargoRun): a clean cargo run as repairs/t14_regress.sh; at the depot checks
# the lounge shutter (shown, solid), the post and repeater hidden, no Shore Leave phase, then both crew back aboard
# before Depart, shots and the payout (expect NET 2,850 when the AUTO dock is soft).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_lib.sh
M=$(mark); echo "MARK $M"
$B "server|NavField template"; sleep 0.5
$B "server|MissionStart Cargo"; sleep 1.5
py "d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)"; sleep 1
$B "server|CargoToHold All"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "server|PreflightAllDone"; sleep 1.5
$B "server|CheckSign All"; sleep 1
$B "server|LaunchNow"
waitlog $M "Cruise leg" 60 >/dev/null
waitlog $M "Arrival distance reached" 200 >/dev/null
waitlog $M "Phase.*Unload" 60 >/dev/null
sleep 2
MV=$(mark); py "s13.vis('server','crd'); s13.vis('client','crd')"; sleep 1
since $MV "VIS crd" | grep -ao "VIS crd [a-z]*\|LoungeShutter[^ ]*\|ShoreLeavePost[^ ]*\|Lounge_Archway[^ ]*\|Lounge_Telescope[^ ]*" | tr '\n' ' '; echo
# the client walks at the shutter from the berth: it must stop (solid)
py "d._lookers.clear(); d.teleport('client',-300,-20,180); d.teleport('server',-120,250,-160); d.look_at('server',(-420,-20,170),keep=True)"; sleep 1.5
wk client -700 -20 6; sleep 0.5
capl s13_cargo_shutter
py "[s13.log('POSTD %s %s hidden %s' % (w, a.get_actor_label(), a.get_editor_property('hidden'))) for w in ('server','client') for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(w), unreal.ShoreLeavePost)]"; sleep 1
since $MV "POSTD" | grep -v Bridge | cut -c40-200
py "d._lookers.clear(); d.teleport('server',60,-1380,-90); d.teleport('client',-60,-1300,-90)"; sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|RefuelFill 100"; sleep 3; $B "server|Depart"; sleep 4
$B "server|PayoutStatus"; sleep 1.5
since $M "Phase\|Shore\|shore\|NET\|Fee recorded\|Rating" | grep -av "Bridge" | cut -c30-220 | head -30
