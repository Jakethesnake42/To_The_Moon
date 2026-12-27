#!/bin/bash
# Headless ragdoll end-pose loop, physics-netcode: many running falls in one session on Lvl_CargoRun (-game -nullrhi).
# ttm.CrewFallLoop (Source/ToTheMoon/Physics/CrewBodyTest.cpp) sprints a body across the hold in a new direction each
# time, makes it limp at a random point of the run, and checks the ragdoll's end pose at rest: hips low (not kneeling),
# the head not below the hips, not face down, at rest in time. The editor must be CLOSED.
#   MODES="host 0 100"  host: the host's own body, one process. A number: a client process with that -PktLag (ms,
#                       -PktLoss 2 unless 0) whose body falls; the server checks its copy and the client logs its own, and
#                       the script prints how far the two copies' pelvises are apart at rest
#                       w<lag>: the same with a third process, a watcher (-PktLag <lag> too) that sees the body as a
#                       simulated proxy. It joins while the first fall lies (a late joiner), and is sent away and back
#                       every REJOIN falls while the body goes down (a late join again); each fall it sees must kick, the
#                       capsule move < 40 cm after its ragdoll came on, and its end pose pass the same 5% rule; the late
#                       falls (at least min(10, the rejoins + 1)) at most 10% bad
#   REJOIN=5            w<lag>: a rejoin every this many falls (0: the watcher joins once)
#   FALLS=30            falls per session (the verdict allows 5% bad falls from 20 falls up, none below; use 60+)
#   FPS=60              t.MaxFPS
#   EXTRA=nofix         extra ttm.CrewFallLoop arguments (nofix: the kneel fix off, for a baseline)
#   OUT=<dir>           absolute log folder (default Saved/CrewFall)
#   PRE="cmd,cmd,"      console commands run first on every process, each with a trailing comma (e.g. "ttm.CrewBody.FallSideDeg 7,")
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/CrewFall}"
FALLS="${FALLS:-30}"
FPS="${FPS:-60}"
MODES="${MODES:-host 0 100}"
EXTRA="${EXTRA:-}"
PRE="${PRE:-}"
REJOIN="${REJOIN:-5}"
mkdir -p "$OUT"
win() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
rc=0
for mode in $MODES; do
  slog="$OUT/server_${mode}${EXTRA:+_$EXTRA}.log"; clog="$OUT/client_${mode}${EXTRA:+_$EXTRA}.log"
  rm -f "$slog" "$clog"
  wlog="$OUT/watch_${mode}${EXTRA:+_$EXTRA}.log"; rm -f "$wlog"
  if [ "$mode" = "host" ]; then
    timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
      -log -abslog="$(win "$slog")" -ExecCmds="t.MaxFPS $FPS,${PRE}ttm.CrewFallLoop $FALLS $EXTRA quit" >/dev/null 2>&1
  else
    lag="${mode#w}"; watch=""; [ "$lag" != "$mode" ] && watch="watch rejoin$REJOIN"
    loss=2; [ "$lag" = "0" ] && loss=0
    timeout 1200 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
      -log -abslog="$(win "$slog")" -ExecCmds="t.MaxFPS $FPS,${PRE}ttm.CrewFallLoop $FALLS server $watch $EXTRA quit" >/dev/null 2>&1 &
    spid=$!
    sleep 20
    timeout 1200 "$EXE" "$ROOT/ToTheMoon.uproject" 127.0.0.1 -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
      -PktLag=$lag -PktLoss=$loss -log -abslog="$(win "$clog")" -ExecCmds="t.MaxFPS $FPS,${PRE}ttm.CrewFallLoop client $EXTRA" >/dev/null 2>&1 &
    cpid=$!
    wpid=""
    if [ -n "$watch" ]; then
      # The watcher joins once the first fall is down (the server holds it down until the watcher is in)
      for i in $(seq 1 300); do grep -aq "CREWFALL limp at" "$slog" 2>/dev/null && break; sleep 1; done
      timeout 1200 "$EXE" "$ROOT/ToTheMoon.uproject" 127.0.0.1 -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
        -PktLag=$lag -PktLoss=$loss -log -abslog="$(win "$wlog")" -ExecCmds="t.MaxFPS $FPS,${PRE}ttm.CrewFallLoop watch" >/dev/null 2>&1 &
      wpid=$!
    fi
    wait $spid 2>/dev/null
    kill $cpid $wpid 2>/dev/null; wait $cpid $wpid 2>/dev/null
  fi
  line=$(grep -a "CREWFALL \(PASS\|FAIL\) [0-9]* falls" "$slog" 2>/dev/null | tail -1 | sed 's/.*CREWFALL //')
  echo "$line" | grep -q "^PASS" || rc=1
  # The ragdoll's wait for the Limp move must end by the move, never by the cap (CrewBody.cpp). Not counted: the watcher's
  # world it is leaving on a rejoin (from its Browse to the next Welcome the connection is closing, no move comes)
  wcap=0
  [ -f "$wlog" ] && wcap=$(awk '/UEngine::Browse Started/{t=1} /Welcomed by server/{t=0} /ragdoll on without the Limp move/{if(!t)n++} END{print n+0}' "$wlog")
  if grep -aq "ragdoll on without the Limp move" "$slog" "$clog" 2>/dev/null || [ "$wcap" -gt 0 ]; then
    rc=1; line="FAIL (a ragdoll wait ended by the cap) $line"
  fi
  printf "%-5s %s\n" "$mode" "${line:-NO RESULT (see $slog)}"
  grep -a "CREWFALL FAIL fall" "$slog" 2>/dev/null | sed 's/.*CREWFALL /      /'
  if [ "$mode" != "host" ]; then
    # Server copy vs the owner's copy of each fall at rest: pelvis apart (2D and height), and the client's own pose checks
    python - "$slog" "$clog" "$wlog" "$FALLS" "$REJOIN" <<'EOF' || rc=1
import re, sys
def falls(path, pat):
    out = {}
    try:
        for l in open(path, encoding='utf-8', errors='replace'):
            m = re.search(pat, l)
            if m:
                out[int(m.group(1))] = m
    except OSError:
        pass
    return out
num = r'(-?[\d.]+)'
vec = r'X=' + num + r', Y=' + num + r', Z=' + num
s = falls(sys.argv[1], r'CREWFALL (?:ok|FAIL) fall (\d+):.*?pelvis (-?\d+) cm up, head (-?\d+) cm below it, front Z (-?[\d.]+).*?pelvis at V[(]' + vec)
c = falls(sys.argv[2], r'CREWFALL client fall (\d+):.*?pelvis (-?\d+) cm up, head (-?\d+) cm below it, front Z (-?[\d.]+).*?pelvis at V[(]' + vec)
gaps, bad = [], 0
for n in sorted(s):
    if n not in c:
        continue
    a, b = s[n], c[n]
    d2 = ((float(a.group(5)) - float(b.group(5))) ** 2 + (float(a.group(6)) - float(b.group(6))) ** 2) ** 0.5
    dz = abs(float(a.group(7)) - float(b.group(7)))
    gaps.append((d2, dz, n))
    if int(b.group(2)) > 25 or int(b.group(3)) > 12 or float(b.group(4)) < -0.3:
        bad += 1
        print('      client FAIL fall %d: pelvis %s cm up, head %s cm below it, front Z %s' % (n, b.group(2), b.group(3), b.group(4)))
if gaps:
    g = sorted(x[0] for x in gaps)
    print('      server vs client at rest, %d of %d falls paired: pelvis apart 2D median %.0f / max %.0f cm (fall %d), height max %.0f cm; client poses bad: %d'
          % (len(gaps), len(s), g[len(g) // 2], g[-1], max(gaps)[2], max(x[1] for x in gaps), bad))
else:
    print('      no paired client falls (see the client log)')
rc = 0
try:
    wtext = open(sys.argv[3], encoding='utf-8', errors='replace').read()
except OSError:
    wtext = None
if wtext is not None:
    # The watcher (third player): its copy of each fall, paired with the server's by number
    w = falls(sys.argv[3], r'CREWFALL watch fall (\d+)( [(]late[)])?: ragdoll on (-?[\d.]+) s after the limp here, the capsule moved (-?\d+) cm after it; at rest (-?[\d.]+) s(?:.*?pelvis (-?\d+) cm up, head (-?\d+) cm below it, front Z (-?[\d.]+).*?pelvis at V[(]' + vec + ')?')
    nokick = wtext.count('no fall kick, the pose starts lying')
    laid = wtext.count('laid out on the back (no fall)')
    kicks = wtext.count(' falls back (')
    rejoin = int(sys.argv[5]) if len(sys.argv) > 5 else 0
    late_want = min(10, 1 + (int(sys.argv[4]) - 1) // rejoin) if rejoin > 0 else 1
    wbad, drag, gaps = 0, 0, []
    late_n, late_bad, late_gaps = 0, 0, []
    for n in sorted(w):
        m = w[n]
        rest = float(m.group(5))
        pose_bad = rest < 0 or rest > 4.0 or m.group(6) is None or int(m.group(6)) > 25 or int(m.group(7)) > 12 or float(m.group(8)) < -0.3
        wbad += 1 if pose_bad else 0
        if m.group(2):
            late_n += 1
            late_bad += 1 if pose_bad else 0
        dragged = int(m.group(4)) >= 40
        drag += 1 if dragged else 0
        if pose_bad or dragged:
            print('      watch FAIL fall %d%s: ragdoll on %s s after the limp, capsule moved %s cm after it; at rest %s s, pelvis %s cm up, head %s cm below it, front Z %s'
                  % (n, m.group(2) or '', m.group(3), m.group(4), m.group(5), m.group(6), m.group(7), m.group(8)))
        if n in s and m.group(9) is not None:
            a = s[n]
            gap = ((float(a.group(5)) - float(m.group(9))) ** 2 + (float(a.group(6)) - float(m.group(10))) ** 2) ** 0.5
            gaps.append(gap)
            if m.group(2):
                late_gaps.append(gap)
    allowed = int(0.05 * len(w)) if len(w) >= 20 else 0
    late_allowed = late_n // 10
    first = w.get(1)
    ok = (len(w) > 0 and wbad <= allowed and drag == 0 and first is not None and first.group(2) and kicks + laid >= len(w)
          and late_n >= late_want and late_bad <= late_allowed)
    g = sorted(gaps)
    lg = sorted(late_gaps)
    print('      watcher %s: %d falls seen (%d of the server\'s), poses bad %d (allowed %d), dragged %d; late falls %d (want >= %d, fall 1 %s), bad %d (allowed %d); kicks %d (want >= %d), no-kick lines %d, laid out %d; pelvis vs server 2D median %s / max %s cm (late: median %s / max %s)'
          % ('PASS' if ok else 'FAIL', len(w), len(s), wbad, allowed, drag, late_n, late_want, 'late' if first is not None and first.group(2) else 'NOT LATE',
             late_bad, late_allowed, kicks, len(w), nokick, laid, '%.0f' % g[len(g) // 2] if g else '-', '%.0f' % g[-1] if g else '-',
             '%.0f' % lg[len(lg) // 2] if lg else '-', '%.0f' % lg[-1] if lg else '-'))
    for n in sorted(w):
        m = w[n]
        if m.group(2):
            print('      watcher late fall %d: ragdoll on %s s after it first saw the body, capsule moved %s cm; at rest %s s, pelvis %s cm up, head %s cm below it, front Z %s'
                  % (n, m.group(3), m.group(4), m.group(5), m.group(6), m.group(7), m.group(8)))
    rc = 0 if ok else 1
sys.exit(rc)
EOF
  fi
done
exit $rc
