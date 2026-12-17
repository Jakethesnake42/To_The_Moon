#!/bin/bash
# New rails (manual Cruise): T1 climb: client EvaOut, grabs the door arch, looks at the nose and holds W ~24 s: the track
# should run arch -> edge drop/flank junction -> port flank -> cone ring (bends carried at >= half speed, rail ends
# continue onto the next rail). T2 AUTO no-shake (on the rail, AUTO on 8 s, still on the rail). T3 unbraced hard turn
# (thrown off expected), T4 braced hard turn (stays).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lmanual
loadlt
grabrail() { $B "client|EvaOut"; sleep 1.2; py "d.key('client','LeftMouseButton',${1:-12})"; sleep 1.0; }
M=$(mark); echo "MARK $M"
py "f6.mon(110,1.0,'RL')"
echo "T1 climb $(mark)"; grabrail 30; $B "client|EvaStatus"; py "d.set_view('client',-10,-90)"; sleep 0.3
py "d.key('client','W',24.0)"; sleep 6; capl t13_climb_6s; sleep 8; capl t13_climb_14s; sleep 11; $B "client|EvaStatus"; capl t13_climb_end; sleep 3
echo "T2 AUTO $(mark)"; grabrail 12; $B "server|NavAuto on"; sleep 8; $B "client|EvaStatus"; $B "server|NavAuto off" "server|NavInput 0 0 0 0"; sleep 3
echo "T3 unbraced turn $(mark)"; grabrail 12; $B "server|NavInput 0 -1 -1 0"; sleep 3; $B "server|NavInput 0 0 0 0"; sleep 2; $B "client|EvaStatus"; sleep 4
echo "T4 braced turn $(mark)"; grabrail 14; py "d.key('client','LeftControl',9)"; sleep 0.8; $B "server|NavInput 0 -1 -1 0"; sleep 3; $B "server|NavInput 0 0 0 0"; sleep 1; $B "client|EvaStatus"; sleep 3
since $M "EVA\]\|MON RL client\|thrown\|shaken\|Felt motion: hard\|ThePower.*outside YES\|^T[1-4] " | grep -v "Bridge\|MON RL |" | cut -c30-230 | head -110
echo "CORR $(corr $M)"
