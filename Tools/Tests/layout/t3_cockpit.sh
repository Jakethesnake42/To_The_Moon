#!/bin/bash
# Layout (d) copilot and (e) cockpit door, plus the DOORS & AIR lamps seen from the copilot seat. Manual Cruise.
# Host sits as pilot, client as copilot; client presses AUTO and turns RANGE from the seat; both shots; lamps forced open/shut;
# both get up; the client opens and shuts the cockpit door from the cabin.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
# SM_ShipExt_NoseCone now has a UCX skin-slab shell (collision complexity Default), so the cone stays on by default.
# CONE=off still turns the cone's pawn/visibility/camera collision off in PIE only (the old bypass).
[ "${SKIPGO:-0}" = "1" ] || lmanual
loadlt; [ "${CONE:-on}" = "off" ] && py "lt.cone_off()"
M=$(mark); echo "MARK $M"
$B "client|EvaSuit off"; sleep 1
echo "D1 sit $(mark)"; py "d.teleport('server',0,-2400,-90); d.teleport('client',20,-2330,-90)"; sleep 1.5
py "p.use('server','FD_PilotSeat')"; sleep 2.5; py "p.use('client','FD_CopilotSeat')"; sleep 2.5
py "f6.st('seated')"; py "d.set_view('server',-8,-90); d.set_view('client',-8,-90)"; sleep 1; capl t3_both_seated
echo "D2 copilot AUTO $(mark)"; py "p.use('client','FD_AutoButton')"; sleep 2.5; capl t3_copilot_auto
echo "D3 copilot RANGE $(mark)"; py "p.use('client','FD_RadarKnob')"; sleep 2.5; py "p.use('client','FD_RadarKnob')"; sleep 2.5; py "p.use('client','FD_AutoButton')"; sleep 2; py "f6.st('after copilot AUTO x2')"
echo "D3b pilot AUTO $(mark)"; py "p.use('server','FD_AutoButton')"; sleep 2.5; py "f6.st('after pilot AUTO on')"; py "p.use('server','FD_AutoButton')"; sleep 2.5; py "f6.st('after pilot AUTO off')"
echo "D4 seat taken $(mark)"; py "p.use('server','FD_CopilotSeat')"; sleep 2
echo "D5 lamps from the copilot seat $(mark)"; py "d.look_at('client',(72.0,-2586.0,103.0))"; sleep 1; py "lt.lamps('D5 shut')"; capl t3_lamps_shut
$B "server|EvaCycle open force"; sleep 2; py "lt.lamps('D5 forced open')"; py "d.look_at('client',(72.0,-2586.0,103.0))"; sleep 1; capl t3_lamps_open
$B "server|EvaCycle close force"; sleep 2; py "lt.lamps('D5 forced shut')"
echo "D6 get up $(mark)"; py "f5.press('client','SpaceBar',0.15)"; sleep 1.5; py "f5.press('server','SpaceBar',0.15)"; sleep 1.5; py "f6.st('up')"
echo "E1 cockpit door $(mark)"; py "d.teleport('client',0,-2110,-90); d.teleport('server',0,-2400,90)"; sleep 1.5; py "p.use('client','FD_CockpitDoor')"; sleep 2.5; capl t3_cockpit_door_open
py "p.use('client','FD_CockpitDoor')"; sleep 2.5; capl t3_cockpit_door_shut
echo "E2 walk through $(mark)"; py "p.use('client','FD_CockpitDoor')"; sleep 2.5; py "d.walk('client',0,-2350,timeout=6.0)"; sleep 7; py "f6.st('through')"
py "p.use('server','FD_CockpitDoor')"; sleep 2.5; py "f6.st('shut from inside')"
llog $M | grep -v "Tuning\|Hull plate\|Reel Eva\|EVA: 11\|locker" | head -80
since $M "Seat\|seat\|Pilot\|pilot\|Deck\]\|Use begin\|refused" | grep -v "Bridge\|LT\]" | cut -c30-250 | head -40
echo "CORR $(corr $M)"
