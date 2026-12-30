#!/bin/bash
# Headless Pillbox P2 gun test, physics-netcode: ttm.PillboxGunTest (Source/ToTheMoon/Flight/PillboxGunTest.cpp) on -game
# -nullrhi -unattended listen servers of Lvl_CargoRun. The editor must be CLOSED (the Editor DLLs). Every process forces
# UPG_Pillbox on; the server runs in the company test sandbox (nothing saved), so parallel runs share no save.
#   solo:  the host on the gun (SAFE ground and docked, one-bolt small, 3-hit medium split, 10 aimed, 5 swerving,
#          overheat, the server refusals, Force off and a restart mid-fire)
#   2p:    gunhost + gunclient, LAG on BOTH ends (-PktLag=$LAG, -PktLoss=2 when LAG > 0): the client on the gun; then
#          the two machines' GUNFRAG lines (split fragment paths) must match
#   late:  gunlatehost busts a small and splits a medium, then gunlateclient joins (history silent, same fragments,
#          one event and bolts for the bust after it joined)
#   bot:   one full field per seed on AUTO, SEEDS="1 2 ..." and BOT=0|1 (PillboxBot): GUNBOT lines
# Usage: bash Tools/Tests/flight/pillbox_gun_headless.sh [solo] [2p] [late] [bot]   (default solo)
#   OUT=<dir> (default Saved/PillboxGunTest)  PORT=7777  FPS=60  LAG=0  SEEDS="1"  BOT=1
#   MAP=/Game/Maps/Test/Lvl_CargoRun
# Parallel runs: give each its own OUT and PORT (the logs and the listen port are all they share).
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/PillboxGunTest}"
FPS="${FPS:-60}"; LAG="${LAG:-0}"; PORT="${PORT:-7777}"; SEEDS="${SEEDS:-1}"; BOT="${BOT:-1}"
MAP="${MAP:-/Game/Maps/Test/Lvl_CargoRun}"
PARTS=("$@"); [ ${#PARTS[@]} -eq 0 ] && PARTS=(solo)
mkdir -p "$OUT"
win() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
ARGS=(-game -nullrhi -nosound -unattended -nosplash -NoVerifyGC -port=$PORT)
FAIL=0

result() {
  local log="$1" name="$2"
  local line; line=$(grep -a "GUNTEST \(PASS\|FAIL\) " "$log" 2>/dev/null | tail -1 | sed 's/.*GUNTEST //')
  printf "%-16s %s\n" "$name" "${line:-NO RESULT (see $log)}"
  grep -a "GUNTEST BAD " "$log" 2>/dev/null | sed 's/.*GUNTEST /    /' | cut -c1-300
  case "$line" in PASS*) ;; *) FAIL=1;; esac
}

# The bust events shown on a machine, per rock (each once)
events() {
  local log="$1" name="$2"
  local dup; dup=$(grep -a "\[Field\] \(Server\|Client\): bust serial " "$log" | sed 's/.*bust serial \([0-9]*\).*/\1/' | sort | uniq -d | tr '\n' ' ')
  local n; n=$(grep -ac "\[Field\] \(Server\|Client\): bust serial " "$log")
  printf "%-16s %s bust events shown%s\n" "$name" "$n" "${dup:+, TWICE: $dup}"
  [ -z "$dup" ] || FAIL=1
}

frags() {
  grep -a "GUNFRAG " "$1" | sed 's/.*GUNFRAG //' | sort
}

frag_compare() {
  local a="$1" b="$2" name="$3"
  local na nb; na=$(frags "$a" | wc -l); nb=$(frags "$b" | wc -l)
  if [ "$na" -gt 0 ] && diff <(frags "$a") <(frags "$b") >/dev/null; then
    printf "%-16s fragment paths identical on both machines (%s lines)\n" "$name" "$na"
  else
    printf "%-16s fragment paths DIFFER or missing (%s vs %s lines)\n" "$name" "$na" "$nb"
    diff <(frags "$a") <(frags "$b") | head -8
    FAIL=1
  fi
}

loss=2; [ "$LAG" = "0" ] && loss=0
for part in "${PARTS[@]}"; do
  if [ "$part" = "solo" ]; then
    log="$OUT/gun_solo.log"; rm -f "$log"
    timeout 1200 "$EXE" "$ROOT/ToTheMoon.uproject" "$MAP?listen" "${ARGS[@]}" -log -abslog="$(win "$log")" \
      -ExecCmds="t.MaxFPS $FPS,ttm.PillboxGunTest gun quit" >/dev/null 2>&1
    result "$log" "solo"; events "$log" "solo"
  elif [ "$part" = "bot" ]; then
    for seed in $SEEDS; do
      log="$OUT/gun_bot${BOT}_seed$seed.log"; rm -f "$log"
      barg=""; [ "$BOT" = "1" ] && barg=" bot"
      timeout 900 "$EXE" "$ROOT/ToTheMoon.uproject" "$MAP?listen" "${ARGS[@]}" -log -abslog="$(win "$log")" \
        -ExecCmds="t.MaxFPS $FPS,ttm.PillboxGunTest gunbot seed $seed$barg quit" >/dev/null 2>&1
      result "$log" "bot$BOT seed $seed"
      grep -a "GUNBOT " "$log" | sed 's/.*GUNBOT /    GUNBOT /'
    done
  elif [ "$part" = "2p" ] || [ "$part" = "late" ]; then
    hrole=gunhost; crole=gunclient
    [ "$part" = "late" ] && { hrole=gunlatehost; crole=gunlateclient; }
    slog="$OUT/gun_${part}_host_lag${LAG}.log"; clog="$OUT/gun_${part}_client_lag${LAG}.log"
    rm -f "$slog" "$clog"
    timeout 1200 "$EXE" "$ROOT/ToTheMoon.uproject" "$MAP?listen" "${ARGS[@]}" -PktLag=$LAG -PktLoss=$loss -log -abslog="$(win "$slog")" \
      -ExecCmds="t.MaxFPS $FPS,ttm.PillboxGunTest $hrole quit" >/dev/null 2>&1 &
    spid=$!
    if [ "$part" = "late" ]; then
      for i in $(seq 1 600); do grep -aq "GUNLATE ready" "$slog" 2>/dev/null && break; kill -0 $spid 2>/dev/null || break; sleep 1; done
    else
      sleep 20
    fi
    timeout 1200 "$EXE" "$ROOT/ToTheMoon.uproject" "127.0.0.1:$PORT" "${ARGS[@]}" -PktLag=$LAG -PktLoss=$loss -log -abslog="$(win "$clog")" \
      -ExecCmds="t.MaxFPS $FPS,ttm.PillboxGunTest $crole quit" >/dev/null 2>&1 &
    cpid=$!
    wait $spid
    for i in $(seq 1 60); do kill -0 $cpid 2>/dev/null || break; sleep 1; done
    kill $cpid 2>/dev/null; wait $cpid 2>/dev/null
    result "$slog" "$part host"; result "$clog" "$part client"
    events "$slog" "$part host"; events "$clog" "$part client"
    frag_compare "$slog" "$clog" "$part frags"
    if [ "$part" = "late" ]; then
      n=$(grep -ac "\[Field\] Client: bust serial " "$clog")
      printf "%-16s late joiner shown %s bust event(s) (want 1: the bust after it joined)\n" "late events" "$n"
      [ "$n" = "1" ] || FAIL=1
    fi
  fi
done
exit $FAIL
