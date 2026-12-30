#!/bin/bash
# Headless Pillbox P2 trigger, feedback and records test, gameplay-coder: ttm.PillboxFxTest
# (Source/ToTheMoon/Flight/PillboxFxTest.cpp) on -game -nullrhi -unattended listen servers of Lvl_CargoRun. The editor
# must be CLOSED (the Editor DLLs). Every process forces UPG_Pillbox on; the server runs in the company test sandbox
# (nothing saved), so parallel runs share no save.
#   solo:  fx, the host on the gun (SAFE clicks, held fire, needle, overheat, HOT, steam, an early server release, a
#          SAVE, the results and record once)
#   2p:    fxhost + fxclient, LAG on BOTH ends (-PktLag=$LAG, -PktLoss=2 when LAG > 0): the client on the gun; the host
#          checks what it played; both FXREC lines (results and record at Payout) must match
#   TRAVEL=1 (solo and 2p only): no sandbox, a servertravel after Payout, the record must come through it. It writes the
#          -unattended test company save (TTM_Test_Company_<n>, never the real one): run it ALONE, not beside other tests.
#   late:  fxlatehost plays solo through the SAVE, then fxlateclient joins (nothing replayed, the server's tuning,
#          the same results and record at Payout)
# Usage: bash Tools/Tests/flight/pillbox_fx_headless.sh [solo] [2p] [late]   (default solo)
#   OUT=<dir> (default Saved/PillboxFxTest)  PORT=7777  FPS=60  LAG=0  MAP=/Game/Maps/Test/Lvl_CargoRun
# Parallel runs: give each its own OUT and PORT (the logs and the listen port are all they share).
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/PillboxFxTest}"
FPS="${FPS:-60}"; LAG="${LAG:-0}"; PORT="${PORT:-7777}"; TRAVEL="${TRAVEL:-0}"
targ=""; [ "$TRAVEL" = "1" ] && targ=" travel"
MAP="${MAP:-/Game/Maps/Test/Lvl_CargoRun}"
PARTS=("$@"); [ ${#PARTS[@]} -eq 0 ] && PARTS=(solo)
mkdir -p "$OUT"
win() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
ARGS=(-game -nullrhi -nosound -unattended -nosplash -NoVerifyGC -port=$PORT)
FAIL=0

result() {
  local log="$1" name="$2"
  local line; line=$(grep -a "FXTEST \(PASS\|FAIL\) " "$log" 2>/dev/null | tail -1 | sed 's/.*FXTEST //')
  printf "%-16s %s\n" "$name" "${line:-NO RESULT (see $log)}"
  grep -a "FXTEST BAD " "$log" 2>/dev/null | sed 's/.*FXTEST /    /' | cut -c1-300
  case "$line" in PASS*) ;; *) FAIL=1;; esac
}

rec() { grep -a "FXREC " "$1" | grep -av "FXREC travel" | tail -1 | sed 's/.*FXREC [a-z]* //'; }

rec_compare() {
  local a; a=$(rec "$1"); local b; b=$(rec "$2")
  if [ -n "$a" ] && [ "$a" = "$b" ]; then
    printf "%-16s results and record the same on both machines (%s)\n" "$3" "$a"
  else
    printf "%-16s results or record DIFFER or missing (host '%s', client '%s')\n" "$3" "$a" "$b"
    FAIL=1
  fi
}

loss=2; [ "$LAG" = "0" ] && loss=0
for part in "${PARTS[@]}"; do
  if [ "$part" = "solo" ]; then
    log="$OUT/fx_solo.log"; rm -f "$log"
    timeout 1200 "$EXE" "$ROOT/ToTheMoon.uproject" "$MAP?listen" "${ARGS[@]}" -log -abslog="$(win "$log")" \
      -ExecCmds="t.MaxFPS $FPS,ttm.PillboxFxTest fx$targ quit" >/dev/null 2>&1
    result "$log" "solo"
    grep -a "FXREC " "$log" | sed 's/.*FXREC /    FXREC /'
  elif [ "$part" = "2p" ] || [ "$part" = "late" ]; then
    hrole=fxhost; crole=fxclient
    [ "$part" = "late" ] && { hrole=fxlatehost; crole=fxlateclient; }
    slog="$OUT/fx_${part}_host_lag${LAG}.log"; clog="$OUT/fx_${part}_client_lag${LAG}.log"
    rm -f "$slog" "$clog"
    timeout 1200 "$EXE" "$ROOT/ToTheMoon.uproject" "$MAP?listen" "${ARGS[@]}" -PktLag=$LAG -PktLoss=$loss -log -abslog="$(win "$slog")" \
      -ExecCmds="t.MaxFPS $FPS,ttm.PillboxFxTest $hrole$targ quit" >/dev/null 2>&1 &
    spid=$!
    if [ "$part" = "late" ]; then
      for i in $(seq 1 600); do grep -aq "FXLATE ready" "$slog" 2>/dev/null && break; kill -0 $spid 2>/dev/null || break; sleep 1; done
    else
      sleep 20
    fi
    timeout 1200 "$EXE" "$ROOT/ToTheMoon.uproject" "127.0.0.1:$PORT" "${ARGS[@]}" -PktLag=$LAG -PktLoss=$loss -log -abslog="$(win "$clog")" \
      -ExecCmds="t.MaxFPS $FPS,ttm.PillboxFxTest $crole$targ quit" >/dev/null 2>&1 &
    cpid=$!
    wait $spid
    for i in $(seq 1 60); do kill -0 $cpid 2>/dev/null || break; sleep 1; done
    kill $cpid 2>/dev/null; wait $cpid 2>/dev/null
    result "$slog" "$part host"; result "$clog" "$part client"
    rec_compare "$slog" "$clog" "$part records"
    [ "$TRAVEL" = "1" ] && grep -a "FXREC travel\|after the travel" "$slog" "$clog" | sed 's/.*FXTEST /    /;s/.*FXREC /    FXREC /' 
    grep -a "differs from the server's" "$clog" | head -2 | sed 's/^/    /'
  fi
done
exit $FAIL
