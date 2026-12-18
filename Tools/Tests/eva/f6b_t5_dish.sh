#!/bin/bash
# F6b test 5 (one AUTO Cruise): the antenna dish and the lanyards. A: Antenna Broken: the dish is torn off and drifts to the
# end of its 3 m cable (seat distance and the server/client gap tracked). B: the client floats 1 m from the dish and
# presses Grab (LMB) at it. C: the client takes the mallet, lets go of it (Grab, no rail in reach): it should dangle about
# 60 cm on its lanyard and bonk; then Grab at it again. D: a hull plate let go outside drifts about 3 s, then lost (100).
# S (PARTS=S, after A or alone): the client grabs the drifting dish and is nudged until the held dish sits in the mast
# cone (40 cm, 30 deg, 0.15 s): it clunks in. Grab it again before the bolts: it comes out ("Not bolted"). Line it up
# again, then 2 wrench bolts: Antenna Fixed (the radar static follows the zone state).
# PARTS (default ABCD) picks the parts; HANG / HANGSTEP set the A track (s). Keep A + the rest inside one Cruise (~57 s).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
py "import usetrace as u; u.put_still('server',-420,-1000,560); d.look_at('server',(0,-850,520),keep=True)"
has() { case "${PARTS:-ABCD}" in *$1*) return 0;; esac; return 1; }
$B "server|ShipDamage Antenna Broken"; sleep 0.3
has A && { echo "A_TEAR $(mark)"; py "f6b.track(f6b.dish_line, ${HANG:-8}.0, ${HANGSTEP:-0.5}, 'DISH')"; sleep 4.5; capl f6b_dish_dangling; sleep $(( ${HANG:-8} - 4 )); }
has S && { has A || sleep 4; echo "S_SEAT $(mark)"
  py "f6b.float_near('client', f6b.dish_centre(), 110, 30)"; sleep 0.4; py "f6b.float_near('client', f6b.dish_centre(), 110, 30)"
  py "d.key('client','LeftMouseButton',0.2)"; sleep 0.8; py "f6b.log('SEAT held ' + f6b.dish_seat_line())"
  lineup() { local m=$(mark); for i in 1 2 3 4 5 6 7 8; do py "f6b.dish_nudge('client', 1.0)"; sleep 0.5; since $m "plugged it back" | grep -q . && break; done; sleep 0.6; }
  lineup; capl f6b_dish_clunk; py "f6b.log('SEAT after lineup ' + f6b.dish_seat_line())"
  echo "S_PULL $(mark)"; py "d.look_at('client', f6b._t(f6b.dish_centre()), keep=True)"; sleep 0.3; py "f6b.aim_report('client')"
  py "d.key('client','LeftMouseButton',0.2)"; sleep 1.0; py "f6b.log('SEAT after regrab ' + f6b.dish_seat_line())"
  lineup; py "f6b.log('SEAT reseated ' + f6b.dish_seat_line())"
  echo "S_BOLT $(mark)"; $B "client|RepairGive Wrench"; sleep 1.0
  # From above: from the side the mast blocks the server's line of sight to the job point (Bolt step, Use box off)
  for i in 1 2; do py "f6b.stand('client','Antenna',${BOLTOUT:-110},0,-20); d.look_at('client', f6b._t(f6b.dish_centre()), keep=True)"; sleep 0.7; py "f6b.aim_report('client')"; sleep 0.2; py "d.key('client','E',1.2)"; sleep 1.8; done
  $B "server|ShipDamageStatus server"; sleep 0.8; py "f6b.log('SEAT bolted ' + f6b.dish_seat_line())"; }
# T (PARTS=T, round 3): side bolts and the pull-out notice. The client seats the dish, takes the wrench and sets bolt 1
# from the side (SIDEOUT cm, default 110, level with the dish); the host (empty hands) pulls the dish out at 1/2 bolts:
# "Not bolted!" should show on the host's screen only. The host lines it up again; the client sets both bolts from the side.
has T && { has A || sleep 4; echo "T_SEAT $(mark)"
  lineup() { local w=${1:-client} m=$(mark); for i in 1 2 3 4 5 6 7 8; do py "f6b.dish_nudge('$w', 1.0)"; sleep 0.5; since $m "plugged it back" | grep -q . && break; done; sleep 0.6; }
  sidebolt() { py "f6b.stand('client','Antenna',15,0,${SIDEOUT:-110}); d.look_at('client', f6b._t(f6b.dish_centre()), keep=True)"; sleep 0.7; py "f6b.aim_report('client')"; sleep 0.2; py "d.key('client','E',1.2)"; sleep 1.8; }
  py "f6b.float_near('client', f6b.dish_centre(), 110, 30)"; sleep 0.4; py "f6b.float_near('client', f6b.dish_centre(), 110, 30)"
  py "d.key('client','LeftMouseButton',0.2)"; sleep 0.8; lineup client
  echo "T_BOLT1 $(mark)"; $B "client|RepairGive Wrench"; sleep 1.0; sidebolt; capl f6b_dish_sidebolt
  echo "T_PULL $(mark)"; py "f6b.float_near('server', f6b.dish_centre(), 110, 30)"; sleep 0.4; py "f6b.float_near('server', f6b.dish_centre(), 110, 30)"; sleep 0.3
  py "f6b.aim_report('server'); d.key('server','LeftMouseButton',0.2)"; sleep 0.4; capl f6b_dish_notbolted; sleep 0.6
  py "f6b.log('T after pull ' + f6b.dish_seat_line())"; lineup server; py "f6b.log('T reseated ' + f6b.dish_seat_line())"
  echo "T_BOLT2 $(mark)"; sidebolt; sidebolt
  $B "server|ShipDamageStatus server"; sleep 0.8; py "f6b.log('T bolted ' + f6b.dish_seat_line())"; }
has B && { has A || sleep 5; echo "B_GRAB $(mark)"; py "f6b.float_near('client', f6b.dish_centre(), 110, 30)"; sleep 0.8; py "f6b.float_near('client', f6b.dish_centre(), 110, 30)"; sleep 0.3
py "f6b.aim_report('client')"; py "d.key('client','LeftMouseButton',1.5)"; sleep 2.0; capl f6b_dish_grab; $B "server|EvaStatus"; sleep 0.5
py "d.key('client','LeftMouseButton',0.1)"; sleep 0.6; }
has C && { CM=$(mark); echo "C_LANYARD $CM"; py "import usetrace as u; u.put_still('client',-520,-1300,300)"; sleep 0.6; $B "client|RepairGive Mallet"; sleep 1.2
py "d.key('client','LeftMouseButton',0.15)"; py "f6b.track(lambda: f6b.tool_line('Mallet'), 6.0, 0.5, 'LANYARD')"; sleep 3.0; capl f6b_lanyard_dangle; sleep 3.2
# aim at the client's own copy of the mallet (bounds centre, led by its drift): what the client's grab ray sees. The new
# view applies a tick later, so the view follows it every frame (follow_tool), then press; up to 3 tries.
py "f6b.follow_tool('Mallet')"; sleep 0.4
for i in 1 2 3; do py "f6b.aim_report('client'); d.key('client','LeftMouseButton',0.2)"; sleep 1.0
  py "f6b.log('LANYARD regrab try ' + f6b.tool_line('Mallet'))"; sleep 0.4; since $CM "LANYARD regrab try.*held True" | grep -q . && break; done
py "f6b.log('LANYARD after grab ' + f6b.tool_line('Mallet'))"; }
has D && { echo "D_LOST $(mark)"; py "d.key('client','LeftMouseButton',0.1)"; sleep 0.5; $B "client|RepairGive HullPlate"; sleep 1.2
py "d.key('client','LeftMouseButton',0.15)"; py "f6b.go_plate('CabinPort', 5.0, 0.5, 'LOST')"; sleep 5.5; }
$B "server|EvaStatus"; sleep 0.6
jlog $M | grep -v "tether is not optional\|Draft"; since $M "TRK\|LANYARD\|Grab\]\|caught\|let go\|5F5A9D7D49B: suit\|Job Antenna" | grep -v "Bridge\]" | cut -c30-300
