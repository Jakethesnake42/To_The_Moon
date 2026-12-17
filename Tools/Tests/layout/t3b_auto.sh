#!/bin/bash
# Copilot AUTO (4ef833f: copilot look 110): manual Cruise; host pilot, client copilot. Probe the seated Use line from both
# seats aimed at FD_AutoButton, then E for real from both seats (AUTO on/off, nobody stands), RANGE from the copilot, and the
# pilot using the copilot seat while seated ("Get up first"). Shots: both seats from the cockpit door.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lmanual
loadlt; py "import importlib, usetrace as u; importlib.reload(u)"
M=$(mark); echo "MARK $M"
$B "client|EvaSuit off"; sleep 1
py "d.teleport('server',0,-2400,-90); d.teleport('client',20,-2330,-90)"; sleep 1.5
py "p.use('server','FD_PilotSeat')"; sleep 2.5; py "p.use('client','FD_CopilotSeat')"; sleep 2.5; py "f6.st('seated')"
py "import usetrace as u; u.seat_limits()"; sleep 0.5
for pair in "client FD_CopilotSeat" "server FD_PilotSeat"; do set -- $pair
  py "p.aim('$1','FD_AutoButton')"; sleep 0.8; py "import usetrace as u; u.probe_seated('$1','AUTO',own_label='$2'); u.scan_seated('$1','$2','FD_AutoButton','$1')"; sleep 0.5
done
echo "COPILOT AUTO $(mark)"; py "p.use('client','FD_AutoButton')"; sleep 2.5; py "f6.st('after copilot AUTO 1')"; py "p.use('client','FD_AutoButton')"; sleep 2.5; py "f6.st('after copilot AUTO 2')"
echo "PILOT AUTO $(mark)"; py "p.use('server','FD_AutoButton')"; sleep 2.5; py "p.use('server','FD_AutoButton')"; sleep 2.5; py "f6.st('after pilot AUTO x2')"
echo "COPILOT RANGE $(mark)"; py "p.use('client','FD_RadarKnob')"; sleep 2.5
echo "OTHER SEAT $(mark)"; py "p.use('server','FD_CopilotSeat')"; sleep 2.5; capl t3b_other_seat
py "p.release_aim('client'); p.release_aim('server')"
echo "DOOR SHOT $(mark)"; py "f5.press('server','SpaceBar',0.15)"; sleep 1.5; py "d.teleport('server',0,-2215,-90); d.set_view('server',-12,-90); d.set_view('client',-8,-90)"; sleep 0.5
py "p.use('server','FD_PilotSeat')"; sleep 2.5; py "d.set_view('client',-8,-90)"; sleep 1; capl t3b_seats_server_seated
since $M "USETRACE\|USESCAN\|SEAT \|CAM \|Use begin\|Deck\]\|refused\|\[F6\]  \|ST \|^COPILOT\|^PILOT\|^OTHER" | grep -v "Bridge" | cut -c30-400
echo "CORR $(corr $M)"
