#!/bin/bash
# F7a under lag (LAG ms, LOSS %): the client pilots, AUTO off, ThrusterLeft Broken, holds ${LEVEL:-0.35} right 12 s
# (key PWM): both machines tracked every 0.25 s (roll / yaw rate / yoke: steady on the client?). Then EngineBay Holed,
# two NavSputter and 14 s of natural coughs: EVENT cough / catch lines per machine with server stamps (same coughs on both).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source flight/f7a_lib.sh
LAG=${LAG:-100}; LOSS=${LOSS:-2}; T=${TAG:-L$LAG}
loadf7a; M0=$(mark); echo "MARK $M0 LAG=$LAG LOSS=$LOSS"
bash net_lag.sh $LAG $LOSS
FIELD=off lcruise; M=$(mark)
py "f7a.events('server'); f7a.events('client')"
py "f7a.seat('client')"; sleep 2.5; $B "server|NavAuto off"; sleep 1.5; $B "server|ShipDamage ThrusterLeft Broken"; sleep 1
H=$(mark); py "f7a.hold('client', ${LEVEL:-0.35}, 12); f7a.track(12, 0.25, ('server','client'), '$T')"; sleep 12.5
py "f7a.release('client')"; sleep 0.5
C=$(mark); $B "server|ShipDamage EngineBay Holed"; sleep 1; $B "server|NavSputter"; sleep 3; $B "server|NavSputter long"; sleep 14
py "f7a.evcount('$T')"; sleep 0.5
bash net_lag.sh 0 0
echo "== hold track (roll, yaw rate) per machine"
for w in server client; do echo "-- $w"; tail -n +$H $LOG | grep -a "FD $T $w" | sed 's/.*yoke/yoke/' | cut -c1-70 | awk 'NR%2==1' | head -24; done
python - "$H" <<'PY'
import re, sys, statistics as st
lines = open(r'C:/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log', encoding='utf-8', errors='replace').read().splitlines()[int(sys.argv[1]):]
for w in ('server', 'client'):
    r = [float(m.group(1)) for l in lines if ' %s mode' % w in l and 'FD ' in l for m in [re.search(r'rate\(Y[-0-9.]+ R([-0-9.]+)\)', l)] if m]
    y = [float(m.group(1)) for l in lines if ' %s mode' % w in l and 'FD ' in l for m in [re.search(r'rate\(Y([-0-9.]+)', l)] if m]
    if r:
        dr = [abs(b - a) for a, b in zip(r, r[1:])]
        print('%s: %d samples, roll rate sd %.2f, mean |step| %.2f, yaw rate mean %.2f sd %.2f' % (w, len(r), st.pstdev(r), st.mean(dr), st.mean(y), st.pstdev(y)))
PY
echo "== coughs per machine (server stamps)"
tail -n +$C $LOG | grep -a "EVENT .* cough\|EVENT .* catch\|EVCOUNT" | grep -av Bridge | cut -c40-200
