#!/bin/bash
# Headless reward loop R3 test, gameplay-coder: runs ttm.UpgradeTest (Source/ToTheMoon/Company/UpgradeTest.cpp) on the
# listen host in two -game -nullrhi processes:
#   Lvl_CargoRun       the tuning defaults, UPG_QuickRatchet ordered / countersigned / returned, ttm.Upgrade.Force, the
#                      tie-down hold times, the self-latch and every case it must not fire, the strap counts, the 18 m
#                      hose, the collar, the clamp on the 1st and 3rd unbraced surge and the port lamp's winks;
#   Lvl_PassengerRun   (ttm.UpgradeTest seats) the cushions, a seated loss x0.6, standing and gains unchanged, thrown -20.
# The company is a test sandbox; every forced ownership goes back to auto. The real company saves must be untouched.
# The editor must be CLOSED (needs the Editor target built). OUT=<dir> sets the log folder (default Saved/UpgradeTest).
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/UpgradeTest}"
mkdir -p "$OUT"
real_saves() { local f s=""; for f in "$ROOT"/Saved/SaveGames/TTM_Company_*.sav; do [ -e "$f" ] && s="$s $(basename "$f"):$(stat -c '%s:%Y' "$f")"; done; echo "${s:- none}"; }
real_before=$(real_saves)
status=0
run_one() {
  local map="$1" args="$2" log="$OUT/$3.log"
  rm -f "$log"
  timeout 700 "$EXE" "$ROOT/ToTheMoon.uproject" "$map?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
    -UseFixedTimeStep -FPS=60 -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
    -ExecCmds="ttm.UpgradeTest $args" >/dev/null 2>&1
  echo "== $3 ($map) =="
  grep -a "UPGRADETEST" "$log" | sed 's/.*UPGRADETEST /UPGRADETEST /'
  grep -aq "UPGRADETEST PASS" "$log" || status=1
}
run_one "/Game/Maps/Test/Lvl_CargoRun" "quit" "upgrade_cargo"
[ -z "$CARGO_ONLY" ] && run_one "/Game/Maps/Test/Lvl_PassengerRun" "seats quit" "upgrade_seats"
real_after=$(real_saves)
if [ "$real_before" != "$real_after" ]; then echo "REALSAVE BAD the real company saves changed ($real_before ->$real_after)"; exit 1; fi
echo "REALSAVE ok every TTM_Company_<n>.sav unchanged ($real_after )"
exit $status
