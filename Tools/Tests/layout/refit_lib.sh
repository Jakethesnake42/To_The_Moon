#!/bin/bash
# Cabin refit C3/C4 test helpers (Docs/ShipLayout_Plan.md section 19). Source after s11_lib.sh (loads11).
# The cabin runs world Y -1630 .. -2400 (bulkhead B, cockpit door at -2400..-2415), the cockpit from -2415, the
# windshield near Y -2870. Shots: Saved/Shots/CabinRefit/<name>_{server,client1,both}.png
RS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/CabinRefit
mkdir -p $RS
capr() { capl "$1" >/dev/null; for t in server client1 both; do cp "/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/${1}_$t.png" "$RS/" 2>/dev/null; done; echo "SHOT $1"; }
# view <who> x y  tx ty tz : teleport (feet on the deck) and look at a point (no lookers kept)
view() { py "d._lookers.clear(); d.teleport('$1',$2,$3); d.look_at('$1',($4,$5,$6))"; }
