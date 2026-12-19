#!/bin/bash
# Stage 9 test helpers (source after blowout/s11_lib.sh and passengers/stage8/s8_lib.sh): s9 on the bridge path, cap9 copies
# shots to Saved/Shots/Stage9. Loading it also makes sure the driver tick runs (d.install): without it no key is ever released.
$B "@py|import sys; p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage9'; sys.path.insert(0, p) if p not in sys.path else None; import importlib, s9; importlib.reload(s9); import cargo_driver as d; d.install()" >/dev/null
P="import cargo_driver as d, pf_driver as p, f5, f6, lt, f7a, s13, s13_nav, px, s11, s8, s9"
S9SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Stage9; mkdir -p $S9SHOTS
cap9() { capl "$1" >/dev/null; for t in server client1 both; do cp "/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/${1}_$t.png" "$S9SHOTS/" 2>/dev/null; done; echo "SHOT $1"; }
# s9log <mark>: the stage 9 lines since the mark (lever, offer, stowaway, payout, S9 probes)
s9log() { tail -n +$1 $LOG | grep -a "\[S9\]\|\[Lever\]\|\[Stowaway\]\|Express\|Lever\|lever\|\[Blowout\]\|\[Pull\]\|\[Outside\]\|OUTSIDE\|Tug\|\[PA\]\|PA:\|Refus\|refus\|Walk-up\|walk-up\|ounty\|Recharge\|recharge" | grep -av "Bridge\]\|LogPython: \[PX\]" | cut -c30-330; }
# offer9 <pattern>: the host (holding the book, beside the stowaway) holds Use 1.3 s on it, aiming at the chest then
# higher (a low aim can hit the seat's buckle box instead), until the log shows <pattern>; prints OFFER ok/FAILED
offer9() { local pat=${1:-offered a walk-up ticket}; for dz in 40 55 25; do local o=$(mark); py "s8.aim_stow('server', $dz, True); f5.press('server','E',1.3,0.25)"; sleep 2.0; tail -n +$o $LOG | grep -aq "$pat" && { echo "OFFER ok (aim +$dz)"; return 0; }; tail -n +$o $LOG | grep -a "Use begin" | grep -av Bridge | cut -c60-200; sleep 1; done; echo "OFFER FAILED"; return 1; }
