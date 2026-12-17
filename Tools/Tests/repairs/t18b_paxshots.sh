#!/bin/bash
# F5 test 18b (Lvl_PassengerRun): art shots from the aisle straight at CabinPort: 3 cups sucked out, then bag L-01 plugging it.
cd $(dirname $0); source f5_lib.sh
$B "server|MissionStart Passenger"; sleep 2; $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 3
py "d.teleport('server', 100, -400, -90); d.teleport('client', 60, -745, 0)"; sleep 1.2
for k in 0 1 2; do py "p.aim('client', 'PX_GibbyFizz')"; sleep 0.3; py "f5.hold_e('client', 0.3)"; sleep 1.2; py "f5.grab('client')"; sleep 0.5; py "f5.put('PaperCup', -120, $((-1120 + 20*k)), $((100 + 15*k)))"; sleep 4.5; done
py "f5.props()"; sleep 0.3
py "d.teleport('client', 10, -1100, 180)"; sleep 1; py "d.set_view('client', 3.0, 180.0)"; sleep 0.4
$B "server|slomo 0.1"; sleep 0.3; N=$(mark); $B "server|ShipDamage CabinPort Holed"; sleep 0.25; cap5 pax_cups_flying; $B "server|slomo 1"
tail -n +$N $LOG | grep -a "Lost through\|plugged" | grep -v Bridge | cut -c30-200
sleep 1.5; $B "server|ShipDamage CabinPort Intact"; sleep 1
py "d.teleport('client', 10, -1100, 180); f5.put('L-01', -120, -1100, 60)"; sleep 1.5
$B "server|ShipDamage CabinPort Holed"; sleep 2
py "d.set_view('client', -8.0, 180.0)"; sleep 0.4; cap5 pax_bag_plugged
