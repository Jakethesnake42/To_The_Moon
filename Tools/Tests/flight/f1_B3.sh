#!/bin/bash
# F1 test B part 3 (Cruise, client seated, AUTO off): cap close-ups, then S / D / Shift / W / A held by the client with
# the moving parts read on both machines mid-hold (f1.parts) and pilot's-eye captures.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f1_lib.sh
M=$(mark); echo "MARK $M"
py "d.teleport('server',-20,-1440,-90); d.look_at('server',(-34,-1525,103),keep=True)"; sleep 1.5
./f1_cap.sh B3_autocap_off >/dev/null
py "d._lookers.pop('client',None); d.set_view('client',-8,-90)"; sleep 1
for k in S D LeftShift W A; do
  py "d.key('client','$k',hold=2.0)"; sleep 1.2
  py "f1.parts('$k'); f1.navline('$k')"; ./f1_cap.sh "B3_key_$k" >/dev/null; sleep 1.5
done
py "f1.parts('released'); f1.navline('released')"; sleep 1
since $M "PARTS\|NAV \|takes the yoke\|AUTO" | cut -c50-420
