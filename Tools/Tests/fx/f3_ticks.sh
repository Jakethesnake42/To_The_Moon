#!/bin/bash
# Which Niagara emitters are simulating right now (PIE): one frame of fx.DumpParticleData, counted per emitter.
# usage: bash f3_ticks.sh [filter-regex]   (emitters with no live particles may not appear)
L=/c/Users/Mulli/Projects/To_the_Moon/Saved/Logs/ToTheMoon.log
B=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/bridge_send.sh
n0=$(wc -l < $L)
$B "server|fx.DumpParticleData 1"; sleep 0.3; $B "server|fx.DumpParticleData 0"; sleep 1.5
tail -n +$n0 $L | grep -o "Tick \[ [^]]*\]" | sort | uniq -c | grep -E "${1:-.}"
