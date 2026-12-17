#!/bin/bash
# F5 test 17 (Lvl_PassengerRun): a Gibby Fizz cup and bag L-01 near CabinPort when it holes: the cup goes out, the bag
# plugs (owner -5 once). Bag pulled away: leak moods -1 per 10 s; re-plugged and unplugged: the clock carries on.
# Then the client foams a seated passenger (-2) and a fire mood check.
cd $(dirname $0); source f5_lib.sh
M=$(mark); echo "MARK $M"
$B "server|MissionStart Passenger"; sleep 2; $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 3
py "d.teleport('server', 100, -400, -90); d.teleport('client', 60, -745, 0)"; sleep 1.2
py "p.aim('client', 'PX_GibbyFizz')"; sleep 0.4; py "f5.hold_e('client', 0.3)"; sleep 2
py "f5.props()"; sleep 0.3
py "d.teleport('client', 100, -460, -90)"; sleep 1.2
py "f5.put('PaperCup', -140, -1060, 120); f5.put('L-01', -120, -1160, 60)"; sleep 1.5
$B "server|PaxStatus"; sleep 0.6
N=$(mark)
$B "server|ShipDamage CabinPort Holed"; sleep 4
[ -n "$CAP" ] && cap5 ${CAP}_bagplug
$B "server|PaxStatus" "server|LeakStatus"; sleep 0.6
py "f5.put('L-01', 100, -300, 60)"; sleep 22            # bag away: leaking, mood ticks
py "f5.put('L-01', -120, -1160, 60)"; sleep 4           # re-plug
py "f5.put('L-01', 100, -300, 60)"; sleep 12            # unplug again: does the clock carry on?
$B "server|PaxStatus"; sleep 0.6
tail -n +$M $LOG | grep -a "\[Leak\]\|poured\|PaperCup\|Lost overboard\|PaxStatus\|mood\|Mood" | grep -v "Bridge\]\|Cmd:" | cut -c30-260
