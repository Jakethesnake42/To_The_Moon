#!/bin/bash
# Headless switch-on S1 field test, physics-netcode: ttm.FieldTest (Source/ToTheMoon/Hazards/FieldSwitchOnTest.cpp) on
# -game -nullrhi -unattended listen servers of Lvl_CargoRun. The editor must be CLOSED (the Editor DLLs).
#   solo:  record, limit and fuel, one process each (JOBS at once)
#   2P:    record with "players 2" on the host and a client (127.0.0.1) running "watch"; the client's light and full
#          wakes must show the host's crossers (4 light: S3 M1 L0; the full spec's 8)
# Usage: bash Tools/Tests/flight/field_headless.sh [solo] [2p]      (default both)
#   OUT=<dir>   logs (default Saved/FieldTest)     JOBS=3     FPS=60 (t.MaxFPS)
#   LAG=0       the client's -PktLag (ms) in the 2P run (-PktLoss 2 when LAG > 0)
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/FieldTest}"
JOBS="${JOBS:-3}"; FPS="${FPS:-60}"; LAG="${LAG:-0}"
PARTS=("$@"); [ ${#PARTS[@]} -eq 0 ] && PARTS=(solo 2p)
mkdir -p "$OUT"
win() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
MAP="/Game/Maps/Test/Lvl_CargoRun?listen"
ARGS=(-game -nullrhi -nosound -unattended -nosplash -NoVerifyGC)
FAIL=0

run_host() {
  local c="$1" log="$2" extra="$3"
  rm -f "$log"
  timeout 1500 "$EXE" "$ROOT/ToTheMoon.uproject" "$MAP" "${ARGS[@]}" -log -abslog="$(win "$log")" \
    -ExecCmds="t.MaxFPS $FPS,ttm.FieldTest $c $extra quit" >/dev/null 2>&1
}

result() {
  local log="$1" name="$2"
  local line; line=$(grep -a "FIELDTEST \(PASS\|FAIL\) " "$log" 2>/dev/null | tail -1 | sed 's/.*FIELDTEST //')
  printf "%-10s %s\n" "$name" "${line:-NO RESULT (see $log)}"
  grep -a "FIELDTEST FAIL " "$log" 2>/dev/null | sed 's/.*FIELDTEST /    /' | cut -c1-260
  case "$line" in PASS*) ;; *) FAIL=1;; esac
}

for part in "${PARTS[@]}"; do
  if [ "$part" = "solo" ]; then
    running=0
    for c in record limit fuel; do
      run_host "$c" "$OUT/field_${c}.log" "" &
      running=$((running + 1))
      if [ $running -ge "$JOBS" ]; then wait -n; running=$((running - 1)); fi
    done
    wait
    for c in record limit fuel; do result "$OUT/field_${c}.log" "$c"; done
  elif [ "$part" = "2p" ]; then
    slog="$OUT/field_2p_host.log"; clog="$OUT/field_2p_client.log"
    rm -f "$slog" "$clog"
    loss=2; [ "$LAG" = "0" ] && loss=0
    run_host record "$slog" "players 2" &
    spid=$!
    sleep 20
    timeout 1500 "$EXE" "$ROOT/ToTheMoon.uproject" 127.0.0.1 "${ARGS[@]}" -PktLag=$LAG -PktLoss=$loss -log -abslog="$(win "$clog")" \
      -ExecCmds="t.MaxFPS $FPS,ttm.FieldTest watch" >/dev/null 2>&1 &
    cpid=$!
    wait $spid
    # The client quits by itself when the host's world goes (ttm.FieldTest watch); this is the fallback
    for i in $(seq 1 30); do kill -0 $cpid 2>/dev/null || break; sleep 1; done
    kill $cpid 2>/dev/null; wait $cpid 2>/dev/null
    result "$slog" "2p host"
    # The client's wakes (Active) against the host's record lines, in order
    host=$(grep -a "FIELDTEST ok   record .* player(s): \(light\|full\) field active" "$slog" | sed 's/.*player(s): \([a-z]*\) field active, crossers \([0-9]*\) (\(S[0-9]* M[0-9]* L[0-9]*\)).*/\1 \2 \3/')
    client=$(grep -a "FIELDTEST client: kind .* field active, crossers [1-9]" "$clog" | sed 's/.*kind \([a-z]*\), maiden [a-z]*, field active, crossers \([0-9]*\) (\(S[0-9]* M[0-9]* L[0-9]*\)).*/\1 \2 \3/')
    echo "    host wakes:   $(echo $host | tr '\n' ' ')"
    echo "    client wakes: $(echo $client | tr '\n' ' ')"
    maiden=$(grep -ac "FIELDTEST client: kind none, maiden yes" "$clog")
    if [ -n "$host" ] && [ "$host" = "$client" ] && [ "$maiden" -ge 1 ]; then
      echo "2p client  PASS the client saw the same kinds and crossers, and the maiden run ($maiden line(s))"
    else
      echo "2p client  FAIL the client's wakes differ from the host's, or no maiden-run line (see $clog)"; FAIL=1
    fi
  fi
done
ls "$ROOT/Saved/SaveGames/" 2>/dev/null | grep -q "^TTM_Company_1.sav$" && echo "NOTE: Saved/SaveGames/TTM_Company_1.sav exists (check it was not made by this run)"
exit $FAIL
