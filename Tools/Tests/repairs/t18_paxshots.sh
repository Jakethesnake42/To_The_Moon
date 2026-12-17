#!/bin/bash
# F5 test 18 (Lvl_PassengerRun): the client foams seated passenger P-02 (mood -2, cooldown), then art shots:
# cups flying out of CabinPort (3 cups poured and dropped by the hole) and bag L-01 plugging it.
cd $(dirname $0); source f5_lib.sh
M=$(mark); echo "MARK $M"
$B "server|MissionStart Passenger"; sleep 2; $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 3
py "d.teleport('server', 100, -400, -90); d.teleport('client', 100, -1300, 90)"; sleep 1.2
$B "client|RepairGive Extinguisher"; sleep 0.8
py "d.look_at('client', (100.0, -1147.0, 110.0))"; sleep 0.3
N=$(mark); py "f5.hold_e('client', 3.0)"; sleep 1.5; cap5 pax_foamed; sleep 2.5
tail -n +$N $LOG | grep -a "foamed\|Foam push\|mood" | grep -v Bridge | cut -c30-200
# cups
py "d.teleport('client', 60, -745, 0)"; sleep 1.2
for k in 1 2 3; do py "p.aim('client', 'PX_GibbyFizz')"; sleep 0.3; py "f5.hold_e('client', 0.3)"; sleep 1.2; py "f5.put('PaperCup_C_$((k-1))', -150, $((-1070 - 25*k)), 110)"; sleep 4.5; done
py "d.teleport('client', 120, -1380, 90); d.teleport('server', 100, -400, -90)"; sleep 1
py "d.look_at('client', (-187.0, -1100.0, 190.0))"; sleep 0.4
N=$(mark); $B "server|ShipDamage CabinPort Holed"; sleep 0.35; cap5 pax_cups_flying
tail -n +$N $LOG | grep -a "Lost through\|plugged\|cup" | grep -v Bridge | cut -c30-200
sleep 2; $B "server|ShipDamage CabinPort Intact"; sleep 1
# bag plug shot
py "d.teleport('client', 60, -1330, 90)"; sleep 1
py "f5.put('L-01', -120, -1150, 60)"; sleep 1.5
$B "server|ShipDamage CabinPort Holed"; sleep 2
py "d.look_at('client', (-187.0, -1100.0, 200.0))"; sleep 0.5; cap5 pax_bag_plugged
$B "server|LeakStatus"; sleep 0.5; tail -n 30 $LOG | grep -a "Leak |" | cut -c30-200
