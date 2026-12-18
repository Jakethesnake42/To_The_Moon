#!/bin/bash
# F6b test 4 (one AUTO Cruise): the bent thruster. ThrusterLeft Broken: the pod tip bends 25 deg (both machines). The
# client stands by GrabRail_11 (46 cm from the port pod's job point), holds the rail (LMB), takes the pry bar and pries:
# hold E with the view pulled 20 deg down: about 3 s solo (HELP=1: the server stands by as a helper, about 1.5 s).
# Then 3 wrench bolts. Tip angle tracked on both machines. WHO=server: the host pries (the client helps with HELP=1).
# E is pressed first and the view pulled 0.4 s later: the host's Use starts the same tick as the press, so a pull in
# the same call becomes its start pitch. AIMPOD=1: aim at the pod body (its tip's bounds centre) instead of the job point.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.2; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
py "f6b.log('TIP before ' + f6b.pod_tip('Port'))"
echo "BREAK $(mark)"; $B "server|ShipDamage ThrusterLeft Broken"; sleep 1.0
py "f6b.log('TIP broken ' + f6b.pod_tip('Port'))"
W=${WHO:-client}; H=$([ "$W" = client ] && echo server || echo client)
if [ "${HELP:-0}" = "1" ]; then py "f6b.stand('$H','ThrusterLeft',90,-35,40)"; else py "f6b.stand('$H','ThrusterLeft',230,40,-120)"; fi; sleep 0.3
# The pod's inboard face is only ~75 cm off the hull skin and few spots are free: the walker's centre goes to RAILAT
# (default -260,-460,0: below and aft of the pod, 61 cm from the door-arch rail EVA_Rail_01, found by a capsule/line-of-sight
# grid search), catches the rail with Grab (LMB), then takes the pry bar.
py "import usetrace as u; u.put_still('$W',${RAILAT:--260,-460,0}); d.look_at('$W',(-233,-520,55),keep=True); f6b.look('$H','ThrusterLeft')"; sleep 0.6
capl f6b_pod_bent
py "d.key('$W','LeftMouseButton',${RAILS:-20}.0)"; sleep 1.0; $B "server|EvaStatus"; sleep 0.5
$B "$W|RepairGive PryBar"; sleep 1.0; if [ "${AIMPOD:-0}" = 1 ]; then py "f6b.look_pod('$W','Port')"; else py "f6b.look('$W','ThrusterLeft',20,0,0)"; fi; sleep 0.5; $B "server|EvaStatus"; sleep 0.4
echo "PRY $(mark)"; py "f6b.track(lambda: f6b.pod_tip('Port') + ' | pitch srv-pc %.1f cli-pc %.1f' % (d.pc('server').get_control_rotation().pitch, d.pc('client').get_control_rotation().pitch), 5.0, 0.25, 'TIP')"
py "d.key('$W','E',4.5)"; sleep 0.4; py "r=d.pc('$W').get_control_rotation(); d.turn('$W', r.yaw, 0.6, r.pitch - 20)"; sleep 1.0; $B "server|EvaStatus"; sleep 0.8; capl f6b_prying; sleep 3.5
echo "BOLT $(mark)"; $B "$W|RepairGive Wrench"; sleep 1.0
for i in 1 2 3; do py "f6b.look('$W','ThrusterLeft',20,0,0); d.key('$W','E',1.2)"; sleep 1.7; done
sleep 0.5; capl f6b_pod_fixed
$B "server|ShipDamageStatus server" "server|EvaStatus"; sleep 1
jlog $M | grep -v "tether is not optional\|Draft"; since $M "TIP\|braced\|Use begin\|Use complete\|refused\|Job ThrusterLeft" | grep -v "Bridge\]" | cut -c30-300 | head -40
