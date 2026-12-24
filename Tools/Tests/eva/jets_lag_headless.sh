#!/bin/bash
# Headless F6e hard-turn lag test, physics-netcode: a -game -nullrhi listen server on Lvl_CargoRun plus one client process
# (127.0.0.1) with emulated lag. The client runs ttm.EvaJetTest turn: STATION HOLD anchored, then a scripted felt push
# shaped like the 2P hard turn (ttm.Eva.TestFelt*, the same on both processes, by server time): a ramp, a hold, a decay
# and a manual Cruise's tail. Then the catch and re-anchor. It counts the client's corrections and asserts the tank cost.
# Real time (t.MaxFPS 60), not -UseFixedTimeStep: a fixed step runs unthrottled, and the lag emulation is in real
# milliseconds. The editor must be CLOSED.
#   LAGS="0 100 200"   client -PktLag (ms) runs, each with -PktLoss (2, 0 for the 0 ms run). On the command line: an
#                      ExecCmds "Net PktLag" runs before the client's game net driver exists and is lost.
#   OUT=<dir>          absolute log folder (default Saved/JetLag)
#   PUSH=260 START=45 SECS=8   the scripted push (peak cm/s2, server world time s, length s including the ramp)
#   RAMP=2.5 DECAY=4 TAIL=35 TAILS=25   ramp-up s, decay s, the tail's push (cm/s2) and its length (s)
#   SPIKE=500          a 0.25 s bump the other way 0.8 s after the push (the lane wall bump in the catch; 0 = none)
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/JetLag}"
LAGS="${LAGS:-0 100 200}"
PUSH="${PUSH:-260}"; START="${START:-45}"; SECS="${SECS:-8}"; SPIKE="${SPIKE:-500}"
RAMP="${RAMP:-2.5}"; DECAY="${DECAY:-4}"; TAIL="${TAIL:-35}"; TAILS="${TAILS:-25}"
FELT="ttm.Eva.TestFeltCmS2 $PUSH,ttm.Eva.TestFeltStartS $START,ttm.Eva.TestFeltSeconds $SECS,ttm.Eva.TestFeltSpikeCmS2 $SPIKE"
FELT="$FELT,ttm.Eva.TestFeltRampS $RAMP,ttm.Eva.TestFeltDecayS $DECAY,ttm.Eva.TestFeltTailCmS2 $TAIL,ttm.Eva.TestFeltTailSeconds $TAILS"
mkdir -p "$OUT"
win() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
for lag in $LAGS; do
  loss=2; [ "$lag" = "0" ] && loss=0
  slog="$OUT/server_${lag}.log"; clog="$OUT/client_${lag}.log"
  rm -f "$slog" "$clog"
  timeout 300 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
    -log -abslog="$(win "$slog")" -ExecCmds="t.MaxFPS 60,$FELT" >/dev/null 2>&1 &
  spid=$!
  sleep 20
  timeout 240 "$EXE" "$ROOT/ToTheMoon.uproject" 127.0.0.1 -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
    -PktLag=$lag -PktLoss=$loss -log -abslog="$(win "$clog")" \
    -ExecCmds="t.MaxFPS 60,$FELT,ttm.EvaJetTest turn quit" >/dev/null 2>&1
  kill $spid 2>/dev/null; wait $spid 2>/dev/null
  line=$(grep -a "JETTEST \(PASS\|FAIL\)" "$clog" 2>/dev/null | tail -1 | sed 's/.*JETTEST //')
  printf "lag %-4s %s\n" "$lag" "${line:-NO RESULT (see $clog)}"
done
