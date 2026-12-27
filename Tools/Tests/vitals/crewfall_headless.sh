#!/bin/bash
# Headless ragdoll end-pose loop, physics-netcode: many running falls in one session on Lvl_CargoRun (-game -nullrhi).
# ttm.CrewFallLoop (Source/ToTheMoon/Physics/CrewBodyTest.cpp) sprints a body across the hold in a new direction each
# time, makes it limp at a random point of the run, and checks the ragdoll's end pose at rest: hips low (not kneeling),
# the head not below the hips, not face down, at rest in time. The editor must be CLOSED.
#   MODES="host 0 100"  host: the host's own body, one process. A number: a client process with that -PktLag (ms,
#                       -PktLoss 2 unless 0) whose body falls; the server checks its copy and the client logs its own, and
#                       the script prints how far the two copies' pelvises are apart at rest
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
mkdir -p "$OUT"
win() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
rc=0
for mode in $MODES; do
  slog="$OUT/server_${mode}${EXTRA:+_$EXTRA}.log"; clog="$OUT/client_${mode}${EXTRA:+_$EXTRA}.log"
  rm -f "$slog" "$clog"
  if [ "$mode" = "host" ]; then
    timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
      -log -abslog="$(win "$slog")" -ExecCmds="t.MaxFPS $FPS,${PRE}ttm.CrewFallLoop $FALLS $EXTRA quit" >/dev/null 2>&1
  else
    loss=2; [ "$mode" = "0" ] && loss=0
    timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
      -log -abslog="$(win "$slog")" -ExecCmds="t.MaxFPS $FPS,${PRE}ttm.CrewFallLoop $FALLS server $EXTRA quit" >/dev/null 2>&1 &
    spid=$!
    sleep 20
    timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" 127.0.0.1 -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
      -PktLag=$mode -PktLoss=$loss -log -abslog="$(win "$clog")" -ExecCmds="t.MaxFPS $FPS,${PRE}ttm.CrewFallLoop client $EXTRA" >/dev/null 2>&1 &
    cpid=$!
    wait $spid 2>/dev/null
    kill $cpid 2>/dev/null; wait $cpid 2>/dev/null
  fi
  line=$(grep -a "CREWFALL \(PASS\|FAIL\) [0-9]* falls" "$slog" 2>/dev/null | tail -1 | sed 's/.*CREWFALL //')
  echo "$line" | grep -q "^PASS" || rc=1
  printf "%-5s %s\n" "$mode" "${line:-NO RESULT (see $slog)}"
  grep -a "CREWFALL FAIL fall" "$slog" 2>/dev/null | sed 's/.*CREWFALL /      /'
  if [ "$mode" != "host" ]; then
    # Server copy vs the owner's copy of each fall at rest: pelvis apart (2D and height), and the client's own pose checks
    python - "$slog" "$clog" <<'EOF'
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
EOF
  fi
done
exit $rc
