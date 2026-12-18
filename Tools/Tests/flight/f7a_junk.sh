#!/bin/bash
# F7a blind glass (F7a.5; checklist "NavJunk tray then foil"). Fresh cargo Cruise (field off). Host in the pilot seat,
# knob to AUTO. NavJunk tray, then foil: JUNK lines (piece spots on both machines; pilot panes at world X < 0), the
# screen channel (5 = NOSE), the seat panel line; shots of the windshield and the monitor. Then the client goes out
# (EvaOut) and stands at the CargoHold job: the AUTO channel should leave NOSE for them; EvaIn. Then NoJunk, Nose Holed
# + RepairJob Nose tape: no NOSE, no "Glass blocked". Then a full knob cycle (KNOB lines, its NOSE detent).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source flight/f7a_lib.sh
$B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva'); import importlib, f6d, f6b; importlib.reload(f6d)"
T=${TAG:-j}; loadf7a; M0=$(mark); echo "MARK $M0"
knob_to() { for i in 1 2 3 4 5 6 7; do local m=$(mark); py "p.use('server','FD_HullCamSelector')"; sleep 0.6
  tail -n +$m $LOG | grep -aq "Selector to $1 by" && return 0; done; echo "KNOB never reached $1"; }
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.3
FIELD=off lcruise; M=$(mark)
py "f7a.seat('server')"; sleep 2; py "d.teleport('client', 40, -2330, -90)"; sleep 0.5
knob_to AUTO; sleep 0.5
py "f7a.junk('server','clean'); f7a.junk('client','clean')"
$B "server|NavJunk tray"; sleep 2.5
py "f7a.junk('server','tray'); f7a.junk('client','tray')"; ns server | grep -a "Glass\|junk\|Junk" | head -3
$B "server|NavJunk foil"; sleep 2.5
py "f7a.junk('server','foil'); f7a.junk('client','foil')"
py "d.look_at('server',(-58,-2620,190), keep=True); d.look_at('client',(-40,-2640,180), keep=True)"; sleep 1; capl f7a${T}_junk_glass
py "d.look_at('server',(-151,-2564,86), keep=True); d.look_at('client',(-151,-2564,86), keep=True)"; sleep 1; capl f7a${T}_junk_nose_feed
py "f6d.feed_png('server','f7a_nose_feed_junk')"
echo "OUT $(mark)"; $B "client|EvaSuit on"; sleep 0.3; $B "client|EvaOut"; sleep 3
py "f6b.stand('client','CargoHold',150,0,0)"; sleep 4.5
py "f7a.junk('server','walker')"; capl f7a${T}_junk_walker
$B "client|EvaIn"; sleep 4; py "f7a.junk('server','walker_in')"
$B "server|ShipDamage Nose NoJunk"; sleep 1; $B "server|ShipDamage Nose Holed"; sleep 1; $B "server|RepairJob Nose tape"; sleep 2
py "f7a.junk('server','taped'); f7a.junk('client','taped')"; capl f7a${T}_taped
$B "server|ShipDamage Nose Fixed"; sleep 1
for i in 1 2 3 4 5 6; do py "p.use('server','FD_HullCamSelector')"; sleep 0.6; py "f6d.knobs('KC$i')"; sleep 0.3; done
sleep 0.5
tail -n +$M $LOG | grep -a "JUNK\|KNOB\|Selector to\|Glass blocked\|NOSE\|EvaOut\|outside" | grep -av "Bridge\]" | cut -c40-330 | head -60
