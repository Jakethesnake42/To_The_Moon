#!/bin/bash
# Test 1 part A: MissionStart Passenger, watch the release (one at a time), host near the gate, client at the bag drop.
cd $(dirname $0); source px_lib.sh
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1
py "d.teleport('server',-60,-200,90); d.set_view('server',-8,90); d.teleport('client',150,330,-90); d.set_view('client',-20,-90)"
sleep 4
py "px.track(('P-01','P-02','P-03','P-04'), 55, 0.25, 'release walk')"
sleep 9; ./px_cap.sh t1_midboard >/dev/null
sleep 47
py "px.state('after 36 s')"; sleep 1
$B "server|PaxStatus"; sleep 1
since $M "LogPassengers\|TRACK\|  P-0\|Error for\|LogMission: Phase"
echo "CORR $(corr $M)"
