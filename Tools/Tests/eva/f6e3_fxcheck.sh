#!/bin/bash
# F6e-3: spawn NS_GibbyJet (Thin 0 at z 8000, Thin 1 at z 8500) and NS_GibbyJetCutOut (z 9000) in the EDITOR world, dump
# one window of particles, count per height band and lifetime (Gas 0.3, Streak 0.12, jet Cough 0.35, cut-out Cough 0.4,
# Wisp 2.0) whether they move and have a scale; then destroy the components. Needs the editor's background throttle off.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e3_lib.sh
E=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva
$B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva'); import importlib, f6e3; importlib.reload(f6e3); f6e3.ed_fx_spawn()"; sleep 0.15
n0=$(mark); $B "editor|fx.DumpParticleData 1"; sleep 0.05; $B "editor|fx.DumpParticleData 0"; sleep 2
python $E/f6e3_pdump.py $LOG $n0 | awk '{z=$0; sub(/.*Z: /,"",z); split(z,a," "); printf "z%d life %s moving %s scaled %s\n", int((a[1]+50)/500)*500, $2, ($(NF-3)>0.05), ($NF>0.001)}' | sort | uniq -c
$B "@py|import f6e3; f6e3.ed_fx_clear()"; sleep 0.5; grep -a "ED_FX_CLEAR" $LOG | tail -1 | sed 's/.*\[F6E3\] //'
