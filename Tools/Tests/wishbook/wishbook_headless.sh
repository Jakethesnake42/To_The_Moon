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
timeout 600 "$EXE" "$ROOT/ToTheMoon.uproject" "/Game/Maps/Test/Lvl_CargoRun?listen" -game -nullrhi -nosound -unattended -nosplash -NoVerifyGC \
  -UseFixedTimeStep -FPS=60 -log -abslog="$(cygpath -w "$log" 2>/dev/null || echo "$log")" \
  -ExecCmds="ttm.WishBookTest quit" >/dev/null 2>&1
grep -a "WISHBOOKTEST\|\[WishBook\]" "$log" | sed 's/.*WISHBOOKTEST /WISHBOOKTEST /'
grep -aq "WISHBOOKTEST PASS" "$log"
