#!/bin/bash
# Headless reward loop R2 test, gameplay-coder: runs ttm.WishBookTest (Source/ToTheMoon/Company/WishBookTest.cpp) on the
# listen host in a -game -nullrhi process on Lvl_CargoRun: the catalogue (says if DT_Catalogue is missing), the Hangar
# hold, solo orders and returns, the money refusals, the countersign, cancel and lapse with a made-up crew of 2, the
# lectern and lever holds, the gate closing the visit. Puts the bank and owned items back at the end.
# The editor must be CLOSED (needs the Editor target built). OUT=<dir> sets the log folder (default Saved/WishBookTest).
ROOT="C:/Users/Mulli/Projects/To_the_Moon"
EXE="C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
OUT="${OUT:-$ROOT/Saved/WishBookTest}"
mkdir -p "$OUT"
log="$OUT/wishbook.log"
rm -f "$log"
# Every real company slot (TTM_Company_<n>.sav; the test saves are TTM_Test_Company_<n>): size and time, and none added
real_saves() { local f s=""; for f in "$ROOT"/Saved/SaveGames/TTM_Company_*.sav; do [ -e "$f" ] && s="$s $(basename "$f"):$(stat -c '%s:%Y' "$f")"; done; echo "${s:- none}"; }
real_before=$(real_saves)
timeout 600 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
  -UseFixedTimeStep -FPS=60 -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
  -ExecCmds="ttm.WishBookTest quit" >/dev/null 2>&1
grep -a "WISHBOOKTEST\|\[WishBook\]" "$log" | sed 's/.*WISHBOOKTEST /WISHBOOKTEST /'
# The real company save must be untouched (-unattended uses TTM_Test_Company_<n>)
real_after=$(real_saves)
if [ "$real_before" != "$real_after" ]; then echo "REALSAVE BAD the real company saves changed ($real_before ->$real_after)"; exit 1; fi
echo "REALSAVE ok every TTM_Company_<n>.sav unchanged ($real_after )"
grep -aq "WISHBOOKTEST PASS" "$log"
