#!/bin/bash
# F6b test 3 (one AUTO Cruise): windshield junk. Nose junk tray + tape; the client scrapes each with 3 strokes (hold E 1.0 s
# while sweeping the view 14 deg); each piece peels and a tumbler copy flies off on both screens (tracked); then
# "Windshield clear". The server watches from 2.5 m off the nose.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
# NOSEBOX=1: widen the nose Use box at runtime (for a level without the layout_place.py DZ_Nose OuterUseExtent fix)
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
$B "server|ShipDamage Nose Junk tray" ; sleep 0.3; $B "server|ShipDamage Nose Junk tape"; sleep 0.8
[ "${NOSEBOX:-0}" = "1" ] && py "f6b.widen_nose_box()"
py "f6b.log('JUNK ' + f6b.junk_line())"
py "f6b.stand('server','Nose',250,40,-90)"; sleep 0.3
for piece in Tray Tape; do
  py "f6b.stand_junk('client','$piece',95)"; sleep 0.8; $B "client|RepairGive Scraper"; sleep 1.0
  [ $piece = Tray ] && { py "f6b.look('server','Nose')"; capl f6b_junk_before; }
  for s in 1 2 3; do
    echo "$piece S$s $(mark)"; py "f6b.look_junk('client','$piece')"; sleep 0.3
    SG=$(( s % 2 == 1 ? 14 : -14 ))
    py "d.key('client','E',1.0); y=d.pc('client').get_control_rotation(); d.turn('client', y.yaw + ($SG), 0.85)"; sleep 1.5
    [ $s = 3 ] && py "f6b.track(f6b.tumblers, ${TUMBLE:-2}.0, 0.25, 'TUMBLE')"
    [ $s = 2 ] && [ $piece = Tray ] && capl f6b_junk_scrape
  done
  sleep 0.4; [ $piece = Tray ] && capl f6b_junk_tumble; sleep 1.0
done
sleep 0.5; capl f6b_junk_clear
py "f6b.log('JUNK ' + f6b.junk_line())"
jlog $M | grep -v "tether is not optional\|Draft"; since $M "TRK\|JUNK" | cut -c30-330
