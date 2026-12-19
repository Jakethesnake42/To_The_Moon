#!/bin/bash
# Milestone 5 R1 test helpers (company save and bank, Docs/RewardLoop_Plan.md section 1): source after blowout/s11_lib.sh.
# capr <name>: shots of both PIE windows to Saved/Shots/RewardR1. clog <mark>: the [Company] lines since the mark.
# ccmd <who> <command...>: a company command on server|client, then its reply lines. stmt <who>: the results screen's
# FULL STATEMENT button pressed on that machine (rc.press). After an editor restart run loads11 first.
$B "@py|import sys; p='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/payout'; sys.path.insert(0,p) if p not in sys.path else None; import rc; import cargo_driver as d; d.install(); p2='C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company'; sys.path.insert(0,p2) if p2 not in sys.path else None; import importlib, r1; importlib.reload(r1)" >/dev/null
R1SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/RewardR1; mkdir -p $R1SHOTS
capr() { capl "$1" >/dev/null; for t in server client1 both; do cp "/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/${1}_$t.png" "$R1SHOTS/" 2>/dev/null; done; echo "SHOT $1"; }
clog() { tail -n +$1 $LOG | grep -a "\[Company\]\|LogCompany" | grep -av "Bridge\]" | cut -c12-24,40-300; }
ccmd() { local who=$1; shift; local m=$(mark); $B "$who|$*"; sleep 1.5; clog $m; }
stmt() { $B "@py|import rc; rc.press('$1','${2:-FULL STATEMENT}')" >/dev/null; sleep 1.2; }
r1t() { local m=$(mark); $B "@py|import r1; r1.texts('$1', '$2')" >/dev/null; sleep 1; tail -n +$m $LOG | grep -a "\[R1\] TEXTS" | cut -c40-1500; }
r1s() { $B "@py|import r1; r1.scroll('$1', '${2:-end}')" >/dev/null; sleep 0.8; }
