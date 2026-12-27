#!/bin/bash
# Headless switch-on S3 test, gameplay-coder: ttm.DispatchTest (Source/ToTheMoon/Mission/DispatchTest.cpp) on -game -nullrhi
# -unattended listen servers of Lvl_PassengerRun. The editor must be CLOSED (the Editor DLLs). Run after
# s3_fill_templates.py and s3_place_console.py (without the console the test spawns one and says so; without C-02 it fails).
#   solo: the host alone (a client's press is simulated with no controller)
#   2p:   the host with "players 2" and a client (127.0.0.1) running "watch": it joins into the Hangar (no clunk or flip
#         replayed), presses as a real client, and its settled views must match the host's, in order
# Usage: bash Tools/Tests/mission/dispatch_headless.sh [solo] [2p]      (default both)
#   OUT=<dir>   logs (default Saved/DispatchTest)     FPS=60     LAG=0 (the client's -PktLag, -PktLoss 2 when LAG > 0)
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/DispatchTest}"
FPS="${FPS:-60}"; LAG="${LAG:-0}"
PARTS=("$@"); [ ${#PARTS[@]} -eq 0 ] && PARTS=(solo 2p)
mkdir -p "$OUT"
win() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
MAP="/Game/Maps/Test/Lvl_PassengerRun?listen"
ARGS=(-game -nullrhi -nosound -unattended -nosplash -NoVerifyGC)
FAIL=0

run_host() {
  local log="$1" extra="$2"
  rm -f "$log"
  timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" "$MAP" "${ARGS[@]}" -log -abslog="$(win "$log")" \
    -ExecCmds="t.MaxFPS $FPS,ttm.DispatchTest host $extra quit" >/dev/null 2>&1
}

result() {
  local log="$1" name="$2"
  local line; line=$(grep -a "DISPATCHTEST \(PASS\|FAIL\) " "$log" 2>/dev/null | tail -1 | sed 's/.*DISPATCHTEST //')
  printf "%-10s %s\n" "$name" "${line:-NO RESULT (see $log)}"
  grep -a "DISPATCHTEST \(FAIL\|note\) " "$log" 2>/dev/null | sed 's/.*DISPATCHTEST /    /' | cut -c1-260
  case "$line" in PASS*) ;; *) FAIL=1;; esac
}

for part in "${PARTS[@]}"; do
  if [ "$part" = "solo" ]; then
    run_host "$OUT/dispatch_solo.log" ""
    result "$OUT/dispatch_solo.log" "solo"
  elif [ "$part" = "2p" ]; then
    slog="$OUT/dispatch_2p_host.log"; clog="$OUT/dispatch_2p_client.log"
    rm -f "$slog" "$clog"
    loss=2; [ "$LAG" = "0" ] && loss=0
    run_host "$slog" "players 2" &
    spid=$!
    sleep 20
    timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" 127.0.0.1 "${ARGS[@]}" -PktLag=$LAG -PktLoss=$loss -log -abslog="$(win "$clog")" \
      -ExecCmds="t.MaxFPS $FPS,ttm.DispatchTest watch" >/dev/null 2>&1 &
    cpid=$!
    wait $spid
    for i in $(seq 1 30); do kill -0 $cpid 2>/dev/null || break; sleep 1; done
    kill $cpid 2>/dev/null; wait $cpid 2>/dev/null
    result "$slog" "2p host"
    # The client's settled views against the host's, from the client's first view on (it joined into the Hangar)
    grep -a "DISPATCHTEST view host: " "$slog" | sed 's/.*DISPATCHTEST view host: //' > "$OUT/views_host.txt"
    grep -a "DISPATCHTEST view client: " "$clog" | sed 's/.*DISPATCHTEST view client: //' > "$OUT/views_client.txt"
    first=$(head -1 "$OUT/views_client.txt")
    start=$(grep -nxF "$first" "$OUT/views_host.txt" | head -1 | cut -d: -f1)
    joined=$(grep -a "DISPATCHTEST client joined: " "$clog" | tail -1 | sed 's/.*DISPATCHTEST //')
    echo "    $joined"
    if [ -n "$first" ] && [ -n "$start" ] && diff -q <(tail -n +"$start" "$OUT/views_host.txt") "$OUT/views_client.txt" >/dev/null; then
      echo "2p client  PASS the client's $(wc -l < "$OUT/views_client.txt") settled views match the host's (from view $start)"
    else
      echo "2p client  FAIL the client's views differ from the host's (see $OUT/views_host.txt and views_client.txt)"; FAIL=1
      diff <(tail -n +"${start:-1}" "$OUT/views_host.txt") "$OUT/views_client.txt" | head -20 | sed 's/^/    /'
    fi
    case "$joined" in *"clunks 0, flips 0"*) echo "2p join    PASS no clunk or flip replayed on joining";;
      *) echo "2p join    FAIL a sound or flip replayed on joining, or no join line"; FAIL=1;; esac
  fi
done
ls "$ROOT/Saved/SaveGames/" 2>/dev/null | grep -q "^TTM_Company_1.sav$" && echo "NOTE: Saved/SaveGames/TTM_Company_1.sav exists (check it was not made by this run)"
exit $FAIL
