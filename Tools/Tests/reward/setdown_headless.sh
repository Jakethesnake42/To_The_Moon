#!/bin/bash
# Headless R3 physics test, physics-netcode: ttm.SetDownTest (Source/ToTheMoon/Physics/SetDownTest.cpp) on one
# -game -nullrhi listen-server process on Lvl_CargoRun: the crate set-down mark (ACargoCrate::WasSetDownByHand,
# IsRestingUntouched, IsRestingOnCargo) for a set-down, a high drop, a throw, a shove, a kick, a stack and a regrab, then
# the 18 m depot hose (UHoseTetherComponent::SetHoseLengthAtRest, reach, the pull back, the drawn segments). Real time
# at t.MaxFPS $FPS (default 60). The editor must be CLOSED.
#   FPS=30     the frame rate
#   OUT=<dir>  absolute log folder (default Saved/SetDownTest)
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/SetDownTest}"
FPS="${FPS:-60}"
mkdir -p "$OUT"
log="$OUT/setdown_${FPS}.log"
rm -f "$log"
timeout 500 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
  -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" -ExecCmds="t.MaxFPS $FPS,log LogCargoPhysics Verbose,ttm.SetDownTest quit" >/dev/null 2>&1
grep -a "SETDOWNTEST \(ok\|FAIL\|PASS\|setup\|hose\|[a-z]*: let go\)" "$log" 2>/dev/null | sed 's/.*SETDOWNTEST /SETDOWNTEST /'
grep -a "set-down:" "$log" 2>/dev/null | sed 's/.*\[Crate\]/  [Crate]/' | head -60
grep -aq "SETDOWNTEST PASS" "$log"
