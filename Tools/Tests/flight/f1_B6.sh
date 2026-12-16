#!/bin/bash
# F1 change 6: the seated pilot (client by default) stays seated through Payout; Space and the mouse wheel do nothing
# under the results screen; the host's CONTINUE (HandleContinueClicked on the host's results widget) still starts the next run.
# Run from Cargo Unload with the pilot seated. Usage: f1_B6.sh [client|server]
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f1_lib.sh
W=${1:-client}
M=$(mark); echo "MARK $M"
waitlog $M "Phase.*Unload" 60 >/dev/null; sleep 1
$B "server|CargoToZone All"; sleep 2; $B "server|SignDelivery"; sleep 3
$B "server|NozzleToPort"; sleep 2; $B "server|RefuelFill 100"; sleep 3; $B "server|Depart"
waitlog $M "Phase.*Payout" 30; sleep 2.5
py "d.key('$W','SpaceBar',hold=0.3)"; sleep 1
py "d.key('$W','MouseScrollUp',hold=0.1)"; sleep 0.5; py "d.key('$W','MouseScrollUp',hold=0.1)"; sleep 1
py "f1.navline('payout')"; ./f1_cap.sh "B6_payout_$W" >/dev/null; sleep 1
$B "@py|ws = unreal.WidgetBlueprintLibrary.get_all_widgets_of_class(unreal.EditorLevelLibrary.get_pie_worlds(False)[0], unreal.RunResultsWidget, False); out('results widgets on host world: %d' % len(ws)); [w.call_method('HandleContinueClicked') for w in ws[:1]]"
sleep 4
py "f1.navline('nextrun')"; sleep 1
since $M "Phase\|\[Deck\]\|leaves\|CONTINUE\|next run\|Next run\|NAV payout\|NAV nextrun\|results widgets\|Mission start" | cut -c30-230
