#!/bin/bash
# a929020 checks in 2P PIE at lag, from a jump (Lvl_PassengerRun): passengers walking to the dome's chair points end within
# about 25 cm (2D), and the one-chime rule (the client in the dome hears the dome speaker's chime only, the host aboard
# the 2D ship PA chime only). For the walk check the lounge's attraction points are destroyed on the server (PIE only,
# nothing saved), so free time can only pick the dome's 10 chairs and 2 telescopes.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dome/t2_lib.sh
loadt2
M=$(mark); echo "MARK $M"
$B "server|NavField off"; sleep 0.3; $B "server|MissionStart Passenger"; sleep 2; $B "server|PaxAboard All"; sleep 2
[ -n "$CHAIRNOPAWN" ] && t "import importlib; importlib.reload(t2); t2.chair_ignore_pawn()" 0.3
t "pts=[a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.PassengerAttractionPoint) if not t2._label(a).startswith('DTK_Pt_')]; [a.destroy_actor() for a in pts]; t2.log('LOUNGE POINTS destroyed on the server: %d' % len(pts))" 0.5
$B "server|MissionJump ShoreLeave"; waitlog $M "\[Client\] Exterior: Depot" 30 >/dev/null; sleep 1
$B "server|ShoreFree"; sleep 0.5
t "t.paxdome(['P-01', 'P-02', 'P-03', 'P-04'], 80, 2.0, 'chairs')"
for k in $(seq 1 16); do sleep 5; t "t2.at_points('chairs $k')" 0.3; done
$B "server|ShoreStatus"; sleep 1
t "d._lookers.clear(); d.teleport('client', 0, 1900, 90)" 0.6; t "d.teleport('client', 300, 2600, 90); d.look_at('client', (-545, 2131, 100), keep=True)" 1
capt t3_chairs_client
t "d.teleport('server', 0, -300, 90)" 0.6; t "d.teleport('server', 0, -1300, -90)" 1
$B "client|au.Debug.Sounds 1" "server|au.Debug.Sounds 1"; sleep 1.5
C=$(mark); $B "server|PaxAboard All"; sleep 0.8; capt t3_chime_dome_client__aboard_server; sleep 1; capt t3_chime_b
$B "client|au.Debug.Sounds 0" "server|au.Debug.Sounds 0"
echo "== log"; tail -n +$M $LOG | grep -a "LOUNGE POINTS\|ATPTS\|PAXDOME\|sets off\|PaxShoreStatus\|\[PA\]\|all aboard\|DomeHorn\|walk.*finish\|last step\|straight" | grep -av "Bridge\]" | cut -c12-24,30-260 | head -60
echo "DONE $(mark)"
