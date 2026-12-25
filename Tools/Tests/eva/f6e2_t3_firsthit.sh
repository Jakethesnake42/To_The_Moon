#!/bin/bash
# F6e-2 test 3: the F6e-1 first-mallet-hit correction (~8 cm at 100/2). The client's (and the server copy's) actor location
# every editor frame from just before E-down to past the kick, for CASE = a (mallet, STATION HOLD on), b (mallet, hold off,
# settled first) or c (empty hand, E at the job point, hold on). Run after a fresh f6e_go.sh. Writes
# Saved/Logs/f6e_firsthit_<case>_<TAG>.txt: the frames plus the Use, recoil, correction and use-focus lines.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e2_lib.sh
loadf6e2
C=${CASE:-a}; T=${TAG:-l100}; OUT=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/f6e_firsthit_${C}_${T}.txt
$B "server|p.NetShowCorrections 1" "client|p.NetShowCorrections 1"
$B "client|EvaHold off"; sleep 0.3; $B "server|ShipDamage CabinPort Dented"; sleep 1
py "f6b.stand('client','CabinPort',95,0,0)"; sleep 0.3; $B "client|EvaJets 100"; sleep 0.3; $B "client|EvaHold on"; sleep 0.5
[ "$C" != c ] && { $B "client|RepairGive Mallet"; sleep 1.5; }
py "f6b.look('client','CabinPort')"; sleep 2.5
[ "$C" = b ] && { $B "client|EvaHold off"; sleep 1.5; }
cat > /c/Users/Mulli/AppData/Local/Temp/claude/s/261878878777/scratchpad/focus.py <<'EOF'
import cargo_driver as d, f6e2
for w in ('client', 'server'):
    pc = d.pc(w)
    try:
        f = pc.get_use_focus_actor()
    except Exception as e:
        f = 'n/a (%s)' % e
    f6e2.log('FOCUS %s pc %s: use focus %s' % (w, pc.get_name(), f.get_name() if hasattr(f, 'get_name') else f))
EOF
$B "@py|exec(open('C:/Users/Mulli/AppData/Local/Temp/claude/s/261878878777/scratchpad/focus.py').read())"; sleep 0.4
A=$(mark); py "f6e2.frames('FH$C', 150)"; sleep 0.25; py "d.key('client','E',0.15)"; sleep 2.6
$B "@py|exec(open('C:/Users/Mulli/AppData/Local/Temp/claude/s/261878878777/scratchpad/focus.py').read())"; sleep 0.4
{ echo "# F6e-2 first-hit trace, case $C ($( [ $C = a ] && echo 'mallet, hold on'; [ $C = b ] && echo 'mallet, hold off'; [ $C = c ] && echo 'empty hand, hold on')), lag $T, $(date)"
  sed -n "$((A-12)),\$p" $LOG | grep -a "\[F6E2\] \(FH$C\|FOCUS\)\|Use begin\|Use end\|tool recoil\|Error for\|server's jets\|mallet hit\|refused\|Bridge\] .*client|E\|key" | grep -av "ERROR on" | cut -c1-330
} > $OUT
echo "WROTE $OUT ($(wc -l < $OUT) lines)"
grep -a "FOCUS\|Use begin\|recoil\|Client: Error\|server's jets\|mallet hit" $OUT | grep -av "is 0.000" | sed 's/LocDiff.*//' | cut -c12-24,40-220
echo "corrections $(cc $A)"
